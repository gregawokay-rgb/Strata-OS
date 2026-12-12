#include "../include/syscall.h"
#include "../include/terminal.h"
#include "../include/scheduler.h"

static inline unsigned char sys_inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void sys_outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static void serial_log(const char *str) {
    while (*str) {
        while ((sys_inb(0x3F8 + 5) & 0x20) == 0);
        sys_outb(0x3F8, (unsigned char)*str++);
    }
}

int sys_getpid(void) {
    return 1;
}

void sys_yield_handler(void) {
    yield();
}

static void sys_write_buf(const char *buf, uint64_t len) {
    if (!buf || len == 0) return;
    if (len > 512ULL) len = 512ULL;
    char tmp[513];
    uint64_t i = 0;
    while (i < len) {
        char ch = buf[i];
        if (ch == '\0') break;
        tmp[i] = ch;
        i++;
    }
    tmp[i] = '\0';
    terminal_print(tmp);
    serial_log(tmp);
}

void syscall_handler(registers_t *regs) {
    if (!regs) return;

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
        case 4: {
            const char *msg = (const char *)(uintptr_t)(regs->rsi ? regs->rsi : regs->rbx);
            uint64_t len = regs->rdx ? regs->rdx : (regs->rcx ? regs->rcx : 128ULL);
            sys_write_buf(msg, len);
            ret = (int)len;
            break;
        }
        default:
            terminal_print("[Syscall] Unknown system call number.\n");
            break;
    }
    regs->eax = (uint32_t)ret;
}
