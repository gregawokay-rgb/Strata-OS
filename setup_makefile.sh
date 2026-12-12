#!/bin/bash
cat << 'MAKEFILE_EOF' > Makefile
CC = cc
NASM = nasm

CFLAGS = -m64 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -mcmodel=kernel -O2 -Wall -Wextra -Iinclude
LDFLAGS = -m64 -no-pie -T linker.ld -nostdlib -Wl,--build-id=none -Wl,--no-warn-rwx-segments -Wl,-z,noexecstack

all: boot/boot.bin kernel.elf kernel.bin disk.img
@echo "[SUCCESS] Build completed successfully."

boot/boot.bin: boot/boot.s
@echo "[ASM] Assembling MBR bootloader..."
$(NASM) -f bin boot/boot.s -o boot/boot.bin

kernel/entry.o: kernel/entry.s
$(NASM) -f elf64 kernel/entry.s -o kernel/entry.o

kernel/isr.o: kernel/isr.s
$(NASM) -f elf64 kernel/isr.s -o kernel/isr.o

kernel/switch.o: kernel/switch.s
$(NASM) -f elf64 kernel/switch.s -o kernel/switch.o

%.o: %.png
@objcopy -I binary -O elf64-x86-64 -B i386:x86-64 --rename-section .data=.rodata $< $@
@objcopy --redefine-sym _binary_$*_png_start=_binary_$*_raw_start $@ $@
@objcopy --redefine-sym _binary_$*_png_end=_binary_$*_raw_end $@ $@

%.o: %.c
@$(CC) $(CFLAGS) -c $< -o $@

kernel/%.o: kernel/%.c
@$(CC) $(CFLAGS) -c $< -o $@

OBJS = kernel/entry.o kernel/isr.o kernel/switch.o kernel/background.o kernel/compositor.o wallpaper.o computer.o recycle.o notepad.o terminal.o taskmgr.o kernel/desktop.o kernel/disk.o kernel/elf.o kernel/fat.o kernel/fs.o kernel/gui.o kernel/idt.o kernel/kernel.o kernel/keyboard.o kernel/mouse.o kernel/net.o kernel/net_stack.o kernel/process.o kernel/rtc.o kernel/scheduler.o kernel/shell.o kernel/socket.o kernel/startmenu.o kernel/taskbar.o kernel/taskmanager.o kernel/terminal.o kernel/usermode.o kernel/vbe.o kernel/vga.o kernel/window.o kernel/sound.o kernel/paging.o kernel/about.o kernel/filemanager.o kernel/boot_log.o kernel/browser.o kernel/http.o kernel/virtio_net.o kernel/debug.o kernel/settings.o kernel/pci.o

kernel.elf: $(OBJS)
$(CC) $(LDFLAGS) -o kernel.elf $^ -lgcc

kernel.bin: kernel.elf
@objcopy -O binary kernel.elf kernel.bin

disk.img: boot/boot.bin kernel.bin
@dd if=/dev/zero of=disk.img bs=1M count=32 2>/dev/null
@dd if=boot/boot.bin of=disk.img bs=512 count=1 conv=notrunc 2>/dev/null
@dd if=kernel.bin of=disk.img bs=512 seek=1 conv=notrunc 2>/dev/null

clean:
@rm -f boot/*.o boot/*.bin kernel/*.o *.o kernel.elf kernel.bin disk.img setup_makefile.sh

run: all
@echo "[RUN] Booting Strata OS natively via disk image..."
@qemu-system-x86_64 -cpu max -boot c -drive file=disk.img,format=raw -m 256M -vga std -serial mon:stdio -net nic,model=virtio -net user
MAKEFILE_EOF
echo "Makefile generated successfully via shell script."
