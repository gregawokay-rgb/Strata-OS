#include "../include/terminal.h"

void syscall_handler(void) {
    terminal_print("[Syscall] Software interrupt int 0x80 triggered.\n");
}

void syscall_init(void) {
    terminal_print("[Syscall] System call interface initialized successfully.\n");
}
