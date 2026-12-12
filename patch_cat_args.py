import os

source_file = "kernel/shell.c"
if not os.path.exists(source_file):
    print(f"[!] Error: {source_file} not found!")
    exit(1)

print(f"[*] Patching argument trimming in {source_file}...")

with open(source_file, "r") as f:
    code = f.read()

improved_cat = """
void cmd_cat(char *args) {
    while (*args == ' ') args++;

    if (!args || strlen(args) == 0) {
        printf("Usage: cat <filename>\\n");
        return;
    }

    char resolved_path[256];
    extern char current_path[256]; 

    if (args[0] == 'C' && args[1] == ':') {
        strcpy(resolved_path, args);
    } else {
        strcpy(resolved_path, current_path);
        if (resolved_path[strlen(resolved_path) - 1] != '\\\\') {
            strcat(resolved_path, "\\\\");
        }
        strcat(resolved_path, args);
    }

    file_t *f = fs_open(resolved_path, "r");
    if (!f) {
        printf("cat: file not found (path: %s)\\n", resolved_path);
        return;
    }

    char buf[128];
    int bytes_read;
    while ((bytes_read = fs_read(f, buf, sizeof(buf) - 1)) > 0) {
        buf[bytes_read] = '\\0';
        printf("%s", buf);
    }
    fs_close(f);
}
"""

with open(source_file, "a") as f:
    f.write("\n" + improved_cat)

print("[*] Rebuilding...")
os.system("make clean && make")
print("[*] Launching QEMU...")
os.system("qemu-system-i386 -kernel strata.bin -m 128M -vga std -serial stdio -drive format=raw,file=disk.img,if=ide,index=0,media=disk -usb -device usb-tablet")
