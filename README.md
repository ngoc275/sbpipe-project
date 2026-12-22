# SBPIPE - Linux Device Driver Final Project

## Overview

A concurrent FIFO character device driver for Linux ARM64.

## Development Environment

- Host: Windows with WSL2
- WSL: Ubuntu 26.04 LTS (x86_64)
- Emulator: QEMU 10.2.1
- Guest: Ubuntu 24.04.5 LTS (ARM64)
- Kernel: 6.8.0-155-generic
- Compiler: GCC 13.3.0
- Virtual CPUs: 4
- Guest RAM: 3072 MB

## Project Structure

- driver/: Kernel module source code
- tests/: User-space test programs
- scripts/: Build and test scripts
- results/: Experimental results and logs
- docs/: Project documentation
- experiments/: Experimental driver variants
