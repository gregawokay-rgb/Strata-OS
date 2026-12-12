import os

shell_path = "kernel/shell.c"
with open(shell_path, "r") as f:
    code = f.read()

# Let us insert a logging print right before command evaluation in shell.c
target = "else if (string_compare(cmd_buffer, \"ls\") == 0) {"
logging_code = """// Diagnostic Log hook
     print_string("[LOG] Executing command buffer: [");
     print_string(cmd_buffer);
     print_string("]\\n");

     else if (string_compare(cmd_buffer, "ls") == 0) {"""

if target in code:
    code = code.replace(target, logging_code, 1)
    with open(shell_path, "w") as f:
        f.write(code)
    print("[*] Successfully added command logging to shell.c")
else:
    print("[!] Target command evaluation block not found.")

