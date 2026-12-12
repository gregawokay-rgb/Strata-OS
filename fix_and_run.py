import os
import subprocess

print("[*] Patching Strata OS source for cat path resolution...")

# Target source file where cmd_cat is defined (adjust if your file is named differently, e.g., shell.c)
source_file = "shell.c" 

if not os.path.exists(source_file):
    # Try finding common alternatives
    for f in ["kernel.c", "main.c", "fs.c"]:
        if os.path.exists(f):
            source_file = f
            break

print(f"[*] Using source file: {source_file}")

# New robust implementation of cmd_cat with proper path concatenation
new_cat_code = """
void cmd_cat(char *args) {
    if (!args || strlen(args) == 0) {
        printf("Usage: cat <filename>\\n");
        return;
    }

    char resolved_path[256];
    extern char current_path[256]; 

    // Handle absolute vs relative paths correctly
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
        printf("cat: file not found\\n");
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

# Read existing code, replace or append cmd_cat
if os.path.exists(source_file):
    with open(source_file, "r") as f:
        content = f.read()
    
    # If old cmd_cat exists, we can replace it, otherwise append
    if "void cmd_cat" in content:
        # Simple marker-based or block replacement can be tricky, 
        # so let's back it up first
        with open(source_file + ".bak", "w") as f:
            f.write(content)
        print("[*] Backup created as source.c.bak")
        
    with open(source_file, "a") as f:
        f.write("\n// Auto-injected fixed cat command\n" + new_cat_code)

print("[*] Compiling project...")
build_res = subprocess.run(["make"], capture_output=True, text=True)
print(build_res.stdout)
if build_res.returncode != 0:
    print("[!] Build failed:")
    print(build_res.stderr)
    exit(1)

print("[*] Launching QEMU...")
os.system("qemu-system-i386 -kernel strata.bin -m 128M -vga std -serial stdio -drive format=raw,file=disk.img,if=ide,index=0,media=disk -usb -device usb-tablet")
