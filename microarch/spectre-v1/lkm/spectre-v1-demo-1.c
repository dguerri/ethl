// SPDX-License-Identifier: CC-BY-4.0
// Copyright (c) 2024-2026 Davide Guerri
//
// This file is licensed under the Creative Commons Attribution 4.0
// International License (CC BY 4.0).
// To view a copy of this license, visit https://creativecommons.org/licenses/by/4.0/

#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/vmalloc.h>

#define FLAG_LEN 128

// Global variables
static struct proc_dir_entry* proc_entry;

/*
 * The 'flag' buffer contains two parts:
 * 1. Safe text ("safe text ") which is legitimately accessible.
 * 2. The actual secret flag appended right after the safe text.
 * The goal of the Spectre attack is to read the secret part bypassing the length check.
 */
static char flag[FLAG_LEN] = { 's','a','f','e',' ','t','e','x','t', ' ' };

/*
 * safe_text_len is the boundary for legitimate access.
 * Any index >= safe_text_len is out-of-bounds and should not be accessed architecturally.
 */
static int safe_text_len = 10;

// Function declarations
static int device_release(struct inode*, struct file*);
static int device_open(struct inode*, struct file*);
static int device_mmap(struct file*, struct vm_area_struct*);
static long device_ioctl(struct file*, unsigned int, unsigned long);
void __exit cleanup_module(void);
int __init init_module(void);

// Device release function
static int device_release(struct inode* inode, struct file* file) {
  void* private_data = file->private_data;

  // Free the memory allocated in device_open
  vfree(private_data);

  return 0;
}

// Device open function
static int device_open(struct inode* inode, struct file* file) {
  void* vmem;

  /*
   * Allocate 1MB of memory. This memory will be shared with the attacker (user space)
   * to act as the flush-and-reload probe array (or side-channel medium).
   * It is mapped to user space via mmap.
   */
  vmem = vmalloc_user(0x100000); // Allocate 1MB of memory
  file->private_data = vmem;

  return 0;
}

// Device mmap function
static int device_mmap(struct file* file, struct vm_area_struct* vma) {
  /*
   * Map the 1MB allocated in device_open into the attacker's user space process.
   * The attacker will monitor cache hits/misses on this memory to extract the secret.
   */
  int ret = remap_vmalloc_range(vma, file->private_data, 0);

  return ret >> 31; // Sign extend the return value
}

/*
 * dependent_chase
 * 
 * This function performs a "pointer chase" to intentionally stall the CPU pipeline.
 * It is used to drastically increase the transient execution window. By forcing the
 * CPU to wait for memory fetches (cache misses), the processor is forced to speculatively
 * execute subsequent instructions (the vulnerable branch) deeper.
 */
static noinline u64 dependent_chase(volatile u8* base_pages, unsigned int iters) {
  u64 state = (u64)READ_ONCE(base_pages[0]);
  unsigned int i;

  for (i = 0; i < iters; ++i) {
    size_t page_offset = (state & 0xffULL) << 12;   /* page stride */
    volatile u8* addr = base_pages + page_offset;
    /* volatile read from attacker-writable page - serial dependency */
    u8 next = *addr;
    /* prevent compiler reordering */
    asm volatile("" : : "r"(next) : "memory");
    state = (u64)next;
  }

  return state & 0xffULL;
}

/* ----------------------------------------------------------------------------------
 * Vulnerable function: device_ioctl
 * 
 * This function contains the Spectre V1 (Bounds Check Bypass) vulnerability.
   ---------------------------------------------------------------------------------- */
static long device_ioctl(struct file* file, unsigned int cmd, unsigned long arg) {
  u8* vm = (u8*)file->private_data;
  /* READ_ONCE to prevent compiler optimizations */
  u64 index = READ_ONCE(vm[0]);   /* attacker-controlled index */
  u64 max_len = READ_ONCE(safe_text_len);
  unsigned int iters = 6666;

  /* 
   * Compute noise in a noinline data-dependent way. 
   * This is what creates a massive delay before evaluating the branch condition.
   * During this delay, the CPU will speculatively execute the branch block.
   */
  u64 noise = dependent_chase(vm + 0x1000, iters);

  /* 
   * do compare in 64-bit to avoid wrap; noise added to both sides -> order preserved
   * 
   * SPECTRE V1 VULNERABILITY:
   * Architecturally, if index >= max_len, this block is bypassed.
   * Speculatively, if the branch predictor is trained to think index < max_len,
   * the CPU will enter this block even for out-of-bounds indexes!
   */
  if ((index + noise) < (max_len + noise)) {
    /*
     * 1. Secret access: flag[index] reads out-of-bounds secret data.
     * 2. Side-channel encoding: The secret data is multiplied by 4096 (<< 12) 
     *    and used as an offset into the shared memory (vm). 4096 is the typical 
     *    memory page size; multiplying by the page size ensures each possible 
     *    byte value maps to an entirely different cache page. This prevents 
     *    hardware spatial prefetchers from accidentally caching adjacent values 
     *    and causing false positives during the side-channel attack.
     * 3. The read `(void)*probe` fetches this specific page into the CPU cache.
     * 
     * Even when the CPU realizes the branch was mispredicted and discards 
     * architectural changes, the cache state remains altered! The attacker can 
     * use a Flush+Reload attack on `vm` to see which page was cached, revealing the secret.
     */
    volatile u8* probe = vm + ((size_t)flag[index] << 12);
    (void)*probe;
    
    // Architecturally expose the legitimate characters (safe text)
    vm[1 + index] = flag[index];
  }

  return 0;
}

// Cleanup module function
void __exit cleanup_module(void) {
  if (proc_entry != NULL)
    proc_remove(proc_entry);
}

// Init module function
int __init init_module(void) {
  struct file* flag_file;
  loff_t pos = 0;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5,6,0)
  static struct proc_ops fops = {
      .proc_open = device_open,
      .proc_release = device_release,
      .proc_mmap = device_mmap,
      .proc_ioctl = device_ioctl,
  };
#else
  static struct file_operations fops = {
      .owner = THIS_MODULE,
      .open = device_open,
      .release = device_release,
      .mmap = device_mmap,
      .unlocked_ioctl = device_ioctl,
  };
#endif

  // Open and read the flag file
  flag_file = filp_open("/flag", O_RDONLY, 0);

  // Read flag content starting at position safe_text_len.
  // The secret flag is appended directly after the "safe text ".
  kernel_read(flag_file, flag + safe_text_len, FLAG_LEN - safe_text_len, &pos);

  // Close the flag file
  filp_close(flag_file, NULL);

  printk(KERN_INFO "spectre_v1_demo_1: flag loaded\n");

  // Create /proc/eth entry. This exposes the device to user space.
  proc_entry = proc_create("eth", 0666, NULL, &fops);

  printk(KERN_INFO "spectre_v1_demo_1: ready!\n");
  return 0;
}

// Module metadata
MODULE_LICENSE("GPL");
MODULE_AUTHOR("dguerri");
MODULE_DESCRIPTION("eth lab spectre demo");
MODULE_VERSION("1.0");
