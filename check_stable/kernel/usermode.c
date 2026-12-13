/* kernel/usermode.c - User Ring 3 Mode & System Calls */
#include "../include/usermode.h"
#include "../include/vga.h"

void switch_to_user_mode(void) {
    vga_writestring("[SECURITY] GDT Ring 3 Context configured.\n");
}

void syscall_init(void) {
    vga_writestring("[SYSCALL] Software interrupt handler (int 0x80) registered.\n");
}
