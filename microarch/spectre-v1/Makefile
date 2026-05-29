# SPDX-License-Identifier: CC-BY-4.0
# Copyright (c) 2024-2026 Davide Guerri
#
# This file is licensed under the Creative Commons Attribution 4.0
# International License (CC BY 4.0).
# To view a copy of this license, visit https://creativecommons.org/licenses/by/4.0/

# Makefile for Spectre demo project
# Builds the user-space exploit and kernel module

# Compiler and flags
CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=gnu99
LDFLAGS = 

# Target executable name
TARGET = exploit-spectre-v1-demo-1
SOURCE = exploit-spectre-v1-demo-1.c

# Subdirectories
SUBDIRS = lkm

.PHONY: all clean $(SUBDIRS)

# Default target
all: $(TARGET) $(SUBDIRS)

# Build the exploit executable
$(TARGET): $(SOURCE)
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Build kernel module in lkm subdirectory
$(SUBDIRS):
	$(MAKE) -C $@

# Clean everything
clean: clean-subdirs
	rm -f $(TARGET)

# Clean subdirectories
clean-subdirs:
	for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir clean; \
	done

# Help target
help:
	@echo "Available targets:"
	@echo "  all       - Build exploit executable and kernel module (default)"
	@echo "  $(TARGET) - Build only the user-space exploit"
	@echo "  lkm       - Build only the kernel module"
	@echo "  clean     - Clean all build artifacts"
	@echo "  help      - Show this help message"
