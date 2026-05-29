# SPDX-License-Identifier: CC-BY-4.0
# Copyright (c) 2024-2026 Davide Guerri
#
# This file is licensed under the Creative Commons Attribution 4.0
# International License (CC BY 4.0).
# To view a copy of this license, visit https://creativecommons.org/licenses/by/4.0/

# Makefile for spectre-v1-demo-1 kernel module (Spectre v1 demo)
obj-m += spectre-v1-demo-1.o
ccflags-y += -O0 # This is key to preserve a decent specuation window

CFLAGS_spectre-v1-demo-1.o := -mindirect-branch=keep -mfunction-return=keep 

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

OBJECT_FILES_NON_STANDARD_spectre-v1-demo-1.o := y