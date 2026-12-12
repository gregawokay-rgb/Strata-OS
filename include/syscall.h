#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>

#define SYS_EXIT        0U
#define SYS_WRITE       1U
#define SYS_READ        2U
#define SYS_YIELD       3U
#define SYS_GETPID      4U
#define SYS_READ_FILE   5U
#define SYS_WRITE_FILE  6U
#define SYS_IPC_SEND    7U
#define SYS_IPC_RECV    8U

typedef struct registers {
uint64_t rax;
uint64_t rbx;
uint64_t rcx;
uint64_t rdx;
uint64_t rsi;
uint64_t rdi;
uint64_t rbp;
uint64_t rsp;
} registers_t;

void syscall_init(void);
void syscall_handler(registers_t *regs);

#endif
