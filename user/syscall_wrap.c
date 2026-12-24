#include <stdint.h>
#include <stddef.h>
#include "../include/syscall.h"

static long do_syscall(uintptr_t num, uintptr_t a0, uintptr_t a1, uintptr_t a2) {
    syscall_frame_t f = {
        .num  = num,
        .arg0 = a0,
        .arg1 = a1,
        .arg2 = a2,
        .arg3 = 0,
        .arg4 = 0,
        .arg5 = 0
    };
    return syscall_dispatch(&f);
}

long sys_write(int fd, const void *buf, size_t len) {
    return do_syscall(SYS_WRITE, (uintptr_t)fd, (uintptr_t)buf, (uintptr_t)len);
}

void sys_exit(int code) {
    (void)do_syscall(SYS_EXIT, (uintptr_t)code, 0, 0);
    for (;;) {}
}
