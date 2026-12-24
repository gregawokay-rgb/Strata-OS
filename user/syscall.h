#ifndef USER_SYSCALL_H
#define USER_SYSCALL_H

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

/* Uses int 0x80 with RAX=num, RDI=a1, RSI=a2, RDX=a3, R10=a4, R8=a5, R9=a6 */
long sys_call6(long num, long a1, long a2, long a3, long a4, long a5, long a6);

long u_exit(int status) __attribute__((noreturn));
long u_getpid(void);
long u_yield(void);
long u_read(int fd, void *buf, size_t len);
long u_write(int fd, const void *buf, size_t len);
int  u_open(const char *path, int flags);
int  u_close(int fd);
void *u_brk(void *addr);
void u_print(const char *s);

#endif
