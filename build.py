import os

def run(cmd):
print(f"[RUN] {cmd}")
if os.system(cmd) != 0:
    print("[ERROR] Build failed!")
    exit(1)

# Clean previous builds
os.system("rm -f boot/*.o boot/*.bin kernel/*.o *.o kernel.elf kernel.bin disk.img")

# Assemble bootloader & asm stubs
run("nasm -f bin boot/boot.s -o boot/boot.bin")
run("nasm -f elf64 kernel/entry.s -o kernel/entry.o")
run("nasm -f elf64 kernel/isr.s -o kernel/isr.o")
run("nasm -f elf64 kernel/switch.s -o kernel/switch.o")

# Compile C files
c_files = [
"kernel/background.c", "kernel/compositor.c", "kernel/desktop.c", "kernel/disk.c",
"kernel/elf.c", "kernel/fat.c", "kernel/fs.c", "kernel/gui.c", "kernel/idt.c",
"kernel/kernel.c", "kernel/keyboard.c", "kernel/mouse.c", "kernel/net.c",
"kernel/net_stack.c", "kernel/process.c", "kernel/rtc.c", "kernel/scheduler.c",
"kernel/shell.c", "kernel/strata_vtx.c", "kernel/strat_term.c", "kernel/socket.c", "kernel/startmenu.c", "kernel/taskbar.c",
"kernel/taskmanager.c", "kernel/terminal.c", "kernel/usermode.c", "kernel/vbe.c",
"kernel/vga.c", "kernel/window.c", "kernel/sound.c", "kernel/paging.c",
"kernel/about.c", "kernel/filemanager.c", "kernel/boot_log.c", "kernel/browser.c",
"kernel/http.c", "kernel/virtio_net.c", "kernel/debug.c", "kernel/settings.c", "kernel/pci.c"
]

cflags = "-m64 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -mcmodel=kernel -O2 -Wall -Wextra -Iinclude"
for f in c_files:
if os.path.exists(f):
    run(f"cc {cflags} -c {f} -o {f.replace('.c', '.o')}")

# Compile assets via objcopy
assets = ["wallpaper", "computer", "recycle", "notepad", "terminal", "taskmgr", "settings"]
for asset in assets:
png = f"{asset}.png"
obj = f"{asset}.o"
if os.path.exists(png):
    run(f"objcopy -I binary -O elf64-x86-64 -B i386:x86-64 --rename-section .data=.rodata {png} {obj}")
    run(f"objcopy --redefine-sym _binary_{asset}_png_start=_binary_{asset}_raw_start {obj} {obj}")
    run(f"objcopy --redefine-sym _binary_{asset}_png_end=_binary_{asset}_raw_end {obj} {obj}")

# Gather all objects
objs = "kernel/entry.o kernel/isr.o kernel/switch.o " + " ".join([f.replace('.c', '.o') for f in c_files]) + " " + " ".join([f"{a}.o" for a in assets])

# Link
ldflags = "-m64 -no-pie -T linker.ld -nostdlib -Wl,--build-id=none -Wl,--no-warn-rwx-segments -Wl,-z,noexecstack"
run(f"cc {ldflags} -o kernel.elf {objs} -lgcc")
run("objcopy -O binary kernel.elf kernel.bin")

# Create disk image
run("dd if=/dev/zero of=disk.img bs=1M count=32 2>/dev/null")
run("dd if=boot/boot.bin of=disk.img bs=512 count=1 conv=notrunc 2>/dev/null")
run("dd if=kernel.bin of=disk.img bs=512 seek=1 conv=notrunc 2>/dev/null")
print("[SUCCESS] Build completed successfully!")
