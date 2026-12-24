#include "syscall.h"

long sys_call6(long num, long a1, long a2, long a3, long a4, long a5, long a6) {
    long ret;
    register long r10 __asm__("r10") = a4;
    register long r8  __asm__("r8")  = a5;
    register long r9  __asm__("r9")  = a6;

    __asm__ volatile (
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8), "r"(r9)
        : "rcx", "r11", "memory"
    );
    return ret;
}

long u_exit(int status) {
    sys_call6(SYS_EXIT, (long)status, 0, 0, 0, 0, 0);
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

long u_getpid(void) {
    return sys_call6(SYS_GETPID, 0, 0, 0, 0, 0, 0);
}

long u_yield(void) {
    return sys_call6(SYS_YIELD, 0, 0, 0, 0, 0, 0);
}

long u_read(int fd, void *buf, size_t len) {
    return sys_call6(SYS_READ, (long)fd, (long)(uintptr_t)buf, (long)len, 0, 0, 0);
}

long u_write(int fd, const void *buf, size_t len) {
    return sys_call6(SYS_WRITE, (long)fd, (long)(uintptr_t)buf, (long)len, 0, 0, 0);
}

int u_open(const char *path, int flags) {
    return (int)sys_call6(SYS_OPEN, (long)(uintptr_t)path, (long)flags, 0, 0, 0, 0);
}

int u_close(int fd) {
    return (int)sys_call6(SYS_CLOSE, (long)fd, 0, 0, 0, 0, 0);
}

void *u_brk(void *addr) {
    long res = sys_call6(SYS_BRK, (long)(uintptr_t)addr, 0, 0, 0, 0, 0);
    return (void *)(uintptr_t)res;
}

void u_print(const char *s) {
    if (!s) return;
    size_t n = 0;
    while (s[n] != '\0') n++;
    if (n > 0) {
        u_write(1, s, n);
    }
}
