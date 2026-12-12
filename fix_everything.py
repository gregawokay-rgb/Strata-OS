import os

# 1. Revert shell.c to remove the broken appended code
shell_path = "kernel/shell.c"
with open(shell_path, "r") as f:
    lines = f.readlines()

clean_lines = []
skip = False
for line in lines:
    if "void cmd_cat(char *args)" in line and line != lines[0]: 
        skip = True
    if not skip:
        clean_lines.append(line)

with open(shell_path, "w") as f:
    f.writelines(clean_lines)
print("[*] Cleaned up kernel/shell.c")
