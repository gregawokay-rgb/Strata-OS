# Strata-OS

A 64-bit freestanding x86_64 hobby operating system featuring a 1080p composited desktop GUI, VirtIO networking, a custom TCP/IP & HTTP stack, FAT filesystem support, native desktop apps, and a built-in scripting language (**Stratanium**).

![Strata-OS Login](True_Strata_Login.png)

## Features
* **Kernel & Architecture:** 64-bit long mode boot via GRUB, custom GDT/IDT, paging, heap memory allocator, preemptive multitasking, and system calls.
* **Graphics & Desktop GUI:** 1080p VBE framebuffer with dirty-rectangle compositing, window manager, taskbar, start menu, and TTF font rendering.
* **Networking Stack:** VirtIO-net driver, ARP, ICMP, TCP, sockets, HTTP client, and experimental TLS 1.2 support.
* **Storage & Filesystems:** ATA/disk driver, virtual filesystem (VFS), and FAT filesystem support.
* **Native Applications:** Terminal, File Manager, Task Manager, Notepad, Settings, and a basic HTML/Web Browser.
* **Stratanium:** An integrated custom programming language with its own parser and evaluator (`stratanium/`).

## Building & Running (QEMU)

### Prerequisites
* `gcc` / `x86_64-elf-gcc` (cross-compiler or freestanding host toolchain)
* `nasm` / `as`
* `grub-mkrescue` & `xorriso`
* `qemu-system-x86_64`

### Build & Boot
```bash
make
qemu-system-x86_64 -cdrom strata.iso -m 512M -netdev user,id=net0 -device virtio-net-pci,netdev=net0 -serial stdio
```

## Project Structure
* `boot/` — Multiboot header and 64-bit transition assembly
* `kernel/` — Core kernel, drivers, networking stack, GUI compositor, and built-in apps
* `include/` — Kernel and subsystem headers
* `src/` — Framebuffer helpers and HTML rendering views
* `stratanium/` — Custom language parser, evaluator, and example `.strat` scripts
* `usb/` — Experimental USB assembly routines

## Development Note
This is an experimental hobby OS built to explore low-level x86_64 systems programming. AI coding assistants were used during development as a pair-programmer to help scaffold subsystems, debug hardware interfaces, and iterate faster.

## License
Distributed under the MIT License. See [LICENSE](LICENSE) for more information.
