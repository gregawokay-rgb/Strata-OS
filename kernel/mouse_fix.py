import os

mouse_code = """/* kernel/mouse.c - PS/2 Mouse Driver */
#include "../include/mouse.h"

#-define PS2_PORT 0x60
#-define PS2_STATUS 0x64

// Basic PS/2 mouse initialization helper
void mouse_init(void) {
    // Enable auxiliary mouse device
    // (Actual port IO depends on your port wrapper functions)
}
"""
print("[+] Mouse driver check ready.")
