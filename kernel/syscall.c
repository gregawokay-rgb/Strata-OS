#include "../include/syscall.h"
#include "../include/terminal.h"
#include "../include/scheduler.h"

static void serial_log(const char *str) {
    while (*str) {
        while ((inb(0x3F8 + 5) & 0x20) == 0);
        outb(0x3F8, *str++);
    }
}

int sys_getpid(void) {
    return 1;
}

void sys_yield_handler(void) {
    yield();
}

void syscall_handler(registers_t *regs) {
    unsigned int syscall_num = regs->eax;
    int ret = -1;

    switch (syscall_num) {
        case 1:
            terminal_print("[Syscall] Process requested exit.\n");
            yield();
            break;
        case 2:
            ret = sys_getpid();
            break;
        case 3:
            sys_yield_handler();
            ret = 0;
            break;
        default:
            terminal_print("[Syscall] Unknown system call number.\n");
            break;
    }
    regs->eax = ret;
}

void syscall_init(void) {
    terminal_print("[Syscall] System call dispatcher & handler initialized.\n");
    serial_log("[Syscall] System call dispatcher & handler initialized.\n");
}
