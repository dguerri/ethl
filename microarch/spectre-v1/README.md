# Spectre v1 (Bounds Check Bypass) Demo

A small educational PoC for Spectre Variant 1.

- `lkm/spectre-v1-demo-1.c` &mdash; vulnerable kernel module. Loads `/flag`
  into a kernel buffer and exposes a bounds-checked `ioctl` via `/proc/eth`.
- `exploit-spectre-v1-demo-1.c` &mdash; user-space exploit. Mistrains the
  branch predictor and uses a Flush+Reload cache side channel to recover the
  bytes past the bounds check.

This README shows how to set up a VM by hand to run it. There is also an
automated Terraform + Ansible flow in the `eth/microarch` repo that does
the same thing.

## 1. VM

Spin up an Ubuntu 24.04 or 26.04 VM with **CPU type `host`** (passthrough) so
the guest sees real speculation/caching. Emulated CPU models like `qemu64`
hide the signal. 2 vCPUs / 4 GiB RAM / 35 GiB disk is plenty.

QEMU/KVM: `-cpu host -enable-kvm`. Proxmox / libvirt: pick the equivalent
host-passthrough option.

## 2. Dependencies

Inside the VM:

```sh
sudo apt update
sudo apt -y dist-upgrade
sudo reboot                        # if the kernel was upgraded

sudo apt -y install \
    build-essential gcc make bc bison flex cpio rsync kmod \
    linux-headers-$(uname -r) \
    libelf-dev libssl-dev libncurses5-dev \
    gdb git
```

`linux-headers-$(uname -r)` must match the running kernel &mdash; reboot first
if you just upgraded.

## 3. The flag

The kernel module reads `/flag` at load time and appends it to the in-kernel
buffer right after the safe prefix `"safe text "`. That string is the secret
the exploit will leak.

```sh
echo -n 'eth{th1s_1s_4_t3st_fl4g_f0r_sp3ctr3_d3m0}' | \
    sudo tee /flag > /dev/null
sudo chmod 0640 /flag
```

The exploit stops on the closing `}` (`FLAG_END`), so keep that sentinel at
the end.

## 4. Build

Copy the `spectre-v1/` directory into the VM (or just `git clone` the repo)
and run:

```sh
cd spectre-v1
make
```

Produces:

- `exploit-spectre-v1-demo-1` &mdash; user-space exploit binary.
- `lkm/spectre-v1-demo-1.ko` &mdash; vulnerable kernel module.

The kernel-module Makefile passes `-O0`, `-mindirect-branch=keep` and
`-mfunction-return=keep`, and marks the object as `OBJECT_FILES_NON_STANDARD`
to keep the speculation window wide and stop retpoline/return-thunk insertion.
Don't "fix" those flags.

## 5. Run it

```sh
sudo insmod lkm/spectre-v1-demo-1.ko
dmesg | tail -n 5
# spectre_v1_demo_1: flag loaded
# spectre_v1_demo_1: ready!

./exploit-spectre-v1-demo-1
```

The exploit pins itself to a CPU, trains the predictor with safe indices,
then probes out-of-bounds indices `10..70` and recovers the secret byte by
byte from cache timing. After a few seconds it prints the flag.

If results look unstable: pin vCPUs to host cores, disable turbo/freq
scaling, or bump `iters` in `dependent_chase()` to widen the speculation
window.

## 6. Cleanup

```sh
sudo rmmod spectre_v1_demo_1
make clean
sudo rm /flag
```

## Layout

```
spectre-v1/
├── Makefile                       # builds user-space exploit + recurses into lkm/
├── exploit-spectre-v1-demo-1.c    # user-space attacker (Flush+Reload)
└── lkm/
    ├── Makefile                   # kbuild for the vulnerable module
    └── spectre-v1-demo-1.c        # vulnerable kernel module, exposes /proc/eth
```
