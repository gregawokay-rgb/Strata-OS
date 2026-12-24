#ifndef STRATA_SYSCALL_H
#define STRATA_SYSCALL_H

#include <stdint.h>
#include <stddef.h>

enum {
    SYS_EXIT       = 0,
    SYS_GETPID     = 1,
    SYS_YIELD      = 2,
    SYS_READ       = 3,
    SYS_WRITE      = 4,
    SYS_OPEN       = 5,
    SYS_CLOSE      = 6,
    SYS_BRK        = 7,
    SYS_MMAP       = 8,
    SYS_READ_FILE  = 9,
    SYS_WRITE_FILE = 10,
    SYS_IPC_SEND   = 11,
    SYS_IPC_RECV   = 12
};

typedef struct {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t int_no, err_code;
    uint64_t rip, cs, rflags, rsp, ss;
} syscall_frame_t;

typedef syscall_frame_t registers_t;

long syscall_dispatch(syscall_frame_t *frame);

#endif
