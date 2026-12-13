/* kernel/terminal.c - Advanced Terminal Subsystem */
#include "../include/terminal.h"
#include "../include/vga.h"

void terminal_subsystem_init(void) {
    vga_writestring("[TERM] Terminal subsystem loaded.\n");
}

void terminal_writeline(const char* text) {
    vga_writestring(text);
    vga_writestring("\n");
}
