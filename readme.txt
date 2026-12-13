Strata OS

Strata OS is a freestanding x86_64 operating system built from scratch, featuring a custom kernel, GUI compositor, TCP/IP networking stack, FAT filesystem support, and native user applications.

Quick Start (One Command)

1. Clone the repository:
   git clone https://github.com/gregawokay-rgb/Strata-OS.git
   cd Strata-OS

2. Install build and QEMU dependencies (Ubuntu / Debian / WSL2):
   sudo apt update
   sudo apt install -y build-essential qemu-system-x86

3. Build and boot Strata OS in one command:
   make run

(Replace `make run` with your exact Makefile target if your build target uses a different name.)

Architecture & Workflow

- Target & Emulator: x86_64 running on QEMU (Q35)
- Development Environment: WSL2 with a custom build toolchain

License

MIT License - see LICENSE for details.

P.S. I was 12 when I built this so feel free to judge
