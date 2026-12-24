CC = cc
NASM = nasm

CFLAGS = -m64 -mno-red-zone -ffreestanding -fno-pie -fno-pic -fno-stack-protector -mcmodel=kernel -O2 -Wall -Wextra -g -mno-sse -mno-sse2 -mno-mmx -mno-avx -Iinclude -MMD -MP
LDFLAGS = -m64 -no-pie -T linker.ld -nostdlib -Wl,--build-id=none -Wl,--no-warn-rwx-segments -Wl,-z,noexecstack

all: boot/boot.bin kernel.elf kernel.bin disk.img
	@echo ""
	@echo "========================================================"
	@echo "   STRATA OS: 64-BIT FREESTANDING KERNEL SUCCESSFUL!    "
	@echo "========================================================"

boot/boot.bin: boot/boot.s
	@echo "[ASM] Assembling MBR bootloader..."
	$(NASM) -f bin boot/boot.s -o boot/boot.bin

boot/boot.o: boot/boot.s
	@echo "[ASM] Assembling bootloader boot.s..."
	$(NASM) -f elf64 boot/boot.s -o boot/boot.o

kernel/entry.o: kernel/entry.s
	@echo "[ASM] Assembling kernel entry point entry.s..."
	$(NASM) -f elf64 kernel/entry.s -o kernel/entry.o

kernel/isr.o: kernel/isr.s
	@echo "[ASM] Assembling interrupt service routines isr.s..."
	$(NASM) -f elf64 kernel/isr.s -o kernel/isr.o

kernel/switch.o: kernel/switch.s
	@echo "[ASM] Assembling context switcher switch.s..."
	$(NASM) -f elf64 kernel/switch.s -o kernel/switch.o

# Dedicated 1920x1080 wallpaper rule with R/B channel swap
login_bg.raw: True_Strata_Login.png
	@echo "[CONVERT] Converting True_Strata_Login.png to raw BGRA 1920x1080..."
	@python3 -c "from PIL import Image; img = Image.open('True_Strata_Login.png').resize((1920, 1080)).convert('RGBA'); r, g, b, a = img.split(); open('login_bg.raw', 'wb').write(Image.merge('RGBA', (b, g, r, a)).tobytes())"

wallpaper.raw: wallpaper.png
	@echo "[CONVERT] Converting wallpaper.png to raw BGRA 1920x1080 via Python..."
	@python3 -c "import sys, subprocess; exec(\"try:\n    from PIL import Image\nexcept ImportError:\n    subprocess.check_call([sys.executable, '-m', 'pip', 'install', 'pillow', '--quiet', '--user'])\n    from PIL import Image\nimg = Image.open('wallpaper.png').resize((1920, 1080)).convert('RGBA')\nr, g, b, a = img.split()\nimg = Image.merge('RGBA', (b, g, r, a))\nopen('wallpaper.raw', 'wb').write(img.tobytes())\")"

# Automatically convert PNG icons to raw 32x32 BGRA buffers with R/B channel swap
%.raw: %.png
	@echo "[CONVERT] Converting PNG icon $< to raw BGRA 32x32 via Python..."
	@python3 -c "import sys, subprocess; exec(\"try:\n    from PIL import Image\nexcept ImportError:\n    subprocess.check_call([sys.executable, '-m', 'pip', 'install', 'pillow', '--quiet', '--user'])\n    from PIL import Image\nimg = Image.open('$<').resize((32,32)).convert('RGBA')\nr, g, b, a = img.split()\nimg = Image.merge('RGBA', (b, g, r, a))\nopen('$@', 'wb').write(img.tobytes())\")"

%.o: %.raw
	@echo "[OBJ] Converting raw asset $< to $@..."
	@objcopy -I binary -O elf64-x86-64 -B i386:x86-64 --rename-section .data=.rodata $< $@

%.o: %.c
	@echo "[CC]  $(CC) $(CFLAGS) -c $< -o $@"
	@$(CC) $(CFLAGS) -c $< -o $@

kernel/%.o: kernel/%.c
	@echo "[CC]  $(CC) $(CFLAGS) -c $< -o $@"
	@$(CC) $(CFLAGS) -c $< -o $@

COMPAT_OBJS = kernel/mm_compat.o kernel/syscall_compat.o kernel/elf_loader.o \
              kernel/driver_core.o kernel/vfs_core.o kernel/compat_demo.o

OBJS = kernel/entry.o kernel/isr.o kernel/switch.o \
       kernel/background.o kernel/compositor.o browser.o computer.o recycle.o kernel/notepad.o kernel/terminal.o \
       kernel/desktop.o kernel/disk.o kernel/elf.o kernel/spk.o kernel/fat.o kernel/fs.o \
       kernel/gui.o kernel/idt.o kernel/kernel.o kernel/keyboard.o kernel/memory.o \
       kernel/mouse.o kernel/net.o kernel/net_stack.o kernel/process.o kernel/ipc.o kernel/rtc.o kernel/scheduler.o \
       kernel/shell.o kernel/strata_vtx.o kernel/strat_term.o kernel/shutdown_dialog.o kernel/socket.o kernel/startmenu.o kernel/taskbar.o \
       kernel/taskmanager.o kernel/usermode.o kernel/vbe.o \
       kernel/vga.o kernel/window.o kernel/sound.o kernel/paging.o kernel/about.o kernel/acpi.o \
       kernel/filemanager.o kernel/settings.o kernel/session.o kernel/boot_log.o \
       kernel/browser.o kernel/pci.o kernel/virtio_net.o kernel/http.o kernel/sha256.o kernel/tls12.o kernel/hmac_sha256.o kernel/usb.o \
       $(COMPAT_OBJS) \
       settings.o notepad.o terminal.o taskmgr.o

-include $(OBJS:.o=.d)

kernel.elf: $(OBJS)
	@echo "[LD]  Linking kernel executable (kernel.elf)..."
	$(CC) $(LDFLAGS) -o kernel.elf $^ -lgcc

kernel.bin: kernel.elf
	@echo "[OBJCOPY] Converting kernel.elf to flat binary..."
	@objcopy -O binary -R .note -R .comment kernel.elf kernel.bin

disk.img: boot/boot.bin kernel.bin wallpaper.raw login_bg.raw
	@echo "[IMG] Initializing 32MB disk image with bootloader, kernel, and wallpaper..."
	@dd if=/dev/zero of=disk.img bs=1M count=32 2>/dev/null
	@dd if=boot/boot.bin of=disk.img bs=512 count=1 conv=notrunc 2>/dev/null
	@dd if=kernel.bin of=disk.img bs=512 seek=1 conv=notrunc 2>/dev/null
	@dd if=wallpaper.raw of=disk.img bs=512 seek=8192 conv=notrunc 2>/dev/null
	@dd if=login_bg.raw of=disk.img bs=512 seek=24576 conv=notrunc 2>/dev/null

clean:
	@echo "[CLN] Removing all build binaries and artifacts..."
	@rm -f boot/*.o boot/*.bin kernel/*.o *.o *.d kernel/*.d kernel/*.elf kernel.bin disk.img *.raw

run: all
	@echo "[RUN] Booting Strata OS natively via 1920x1080 QEMU display..."
	@qemu-system-x86_64 \
		-machine q35,pcspk-audiodev=snd0 \
		-audiodev pa,id=snd0 \
		-cpu max \
		-smp 4 \
		-m 4G \
		-vga std \
		-device qemu-xhci \
		-device usb-tablet \
		-boot c \
		-device piix3-ide,id=ide0 \
		-drive id=disk0,file=disk.img,format=raw,if=none \
		-device ide-hd,drive=disk0,bus=ide0.0 \
		-net nic,model=virtio \
		-net user,hostfwd=tcp::8080-:8000 \
		-rtc base=localtime \
		-serial stdio

kernel/idt.o: kernel/idt.c
	@echo "[CC]  $(CC) $(CFLAGS) -mgeneral-regs-only -c $< -o $@"
	@$(CC) $(CFLAGS) -mgeneral-regs-only -c $< -o $@

test: all
	@echo "[TEST] Running headless QEMU serial boot check..."
	@timeout 5s qemu-system-x86_64 \
		-machine q35 \
		-cpu max \
		-smp 2 \
		-m 1G \
		-display none \
		-serial stdio \
		-drive file=disk.img,format=raw,if=ide \
		-no-reboot || true

strat_eval: stratanium/eval.c
	@echo "[CC] Building Stratanium evaluator strat_eval..."
	$(CC) -O2 -Wall -Wextra -g stratanium/eval.c -o strat_eval
