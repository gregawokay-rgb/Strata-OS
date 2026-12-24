#include <stdint.h>
#include <stddef.h>
#include "../include/syscall.h"
#include "../include/mm.h"
#include "../include/ipc.h"
#include "../include/process.h"
#include "../include/terminal.h"

#define ERR_NOMEM  (-12L)
#define ERR_FAULT  (-14L)
#define ERR_INVAL  (-22L)
#define ERR_NOSYS  (-38L)

#define BRK_BASE   0x08000000ULL
#define BRK_LIMIT  0xB0000000ULL

extern void schedule(void);
extern int fs_read_file(const char *filename, unsigned char *buffer, int max_size);
extern int fs_write_file(const char *filename, const unsigned char *buffer, int size);
extern int fd_open(const char *path, int flags);
extern long fd_read(int fd, void *ubuf, size_t len);
extern long fd_write(int fd, const void *ubuf, size_t len);
extern int fd_close(int fd);

static uintptr_t current_brk = (uintptr_t)BRK_BASE;

static int copy_cstr_from_user(char *kdst, size_t kdst_sz, uintptr_t usrc) {
    if (!kdst || kdst_sz < 2 || !usrc) return -1;
    if (!user_range_valid(usrc, kdst_sz)) return -1;
    if (copy_from_user(kdst, (const void *)usrc, kdst_sz - 1) != 0) return -1;
    kdst[kdst_sz - 1] = '\0';
    return 0;
}

static void write_terminal_bytes(const char *s, size_t len) {
    char tmp[128];
    size_t pos = 0;
    while (pos < len) {
        size_t n = len - pos;
        if (n > sizeof(tmp) - 1U) n = sizeof(tmp) - 1U;
        for (size_t i = 0; i < n; i++) tmp[i] = s[pos + i];
        tmp[n] = '\0';
        terminal_print(tmp);
        pos += n;
    }
}

static long sys_write_impl(int fd, uintptr_t ubuf_addr, size_t len) {
    if (len == 0) return 0;
    if (!user_range_valid(ubuf_addr, len)) return ERR_FAULT;

    if (fd == 1 || fd == 2) {
        char kbuf[256];
        size_t total = 0;
        while (total < len) {
            size_t chunk = len - total;
            if (chunk > sizeof(kbuf)) chunk = sizeof(kbuf);
            if (copy_from_user(kbuf, (const void *)(ubuf_addr + total), chunk) != 0) {
                return ERR_FAULT;
            }
            write_terminal_bytes(kbuf, chunk);
            total += chunk;
        }
        return (long)total;
    }

    return fd_write(fd, (const void *)ubuf_addr, len);
}

long syscall_dispatch(syscall_frame_t *frame) {
    if (!frame) return ERR_INVAL;

    long ret = ERR_NOSYS;

    switch (frame->rax) {
        case SYS_EXIT: {
            int cur_pid = (int)frame->rdi;
            if (cur_pid > 0 && cur_pid < MAX_PROCESSES) {
                process_terminate(cur_pid);
            }
            terminal_print("[Syscall] Process requested exit.\n");
            schedule();
            ret = 0;
            break;
        }

        case SYS_GETPID:
            ret = 1;
            break;

        case SYS_YIELD:
            schedule();
            ret = 0;
            break;

        case SYS_READ:
            if (frame->rdx > 0 && !user_range_valid((uintptr_t)frame->rsi, (size_t)frame->rdx)) {
                ret = ERR_FAULT;
                break;
            }
            ret = fd_read((int)frame->rdi, (void *)(uintptr_t)frame->rsi, (size_t)frame->rdx);
            break;

        case SYS_WRITE:
            ret = sys_write_impl((int)frame->rdi, (uintptr_t)frame->rsi, (size_t)frame->rdx);
            break;

        case SYS_OPEN: {
            char path[128];
            if (copy_cstr_from_user(path, sizeof(path), (uintptr_t)frame->rdi) != 0) {
                ret = ERR_FAULT;
                break;
            }
            ret = fd_open(path, (int)frame->rsi);
            break;
        }

        case SYS_CLOSE:
            ret = fd_close((int)frame->rdi);
            break;

        case SYS_BRK: {
            uintptr_t addr = (uintptr_t)frame->rdi;
            if (addr != 0) {
                if (addr < (uintptr_t)BRK_BASE || addr > (uintptr_t)BRK_LIMIT) {
                    ret = ERR_INVAL;
                    break;
                }
                current_brk = addr;
            }
            ret = (long)current_brk;
            break;
        }

        case SYS_MMAP: {
            size_t len = (size_t)frame->rsi;
            if (len == 0) {
                ret = ERR_INVAL;
                break;
            }
            size_t pages = (len + PAGE_SIZE - 1U) / PAGE_SIZE;
            if (current_brk > (uintptr_t)BRK_LIMIT ||
                pages > ((uintptr_t)BRK_LIMIT - current_brk) / PAGE_SIZE) {
                ret = ERR_NOMEM;
                break;
            }
            for (size_t i = 0; i < pages; i++) {
                if (!pmm_alloc_page()) {
                    ret = ERR_NOMEM;
                    goto out;
                }
            }
            uintptr_t base = current_brk;
            current_brk += pages * PAGE_SIZE;
            ret = (long)base;
            break;
        }

        case SYS_READ_FILE: {
            char path[128];
            int max_sz = (int)frame->rdx;
            if (max_sz <= 0 || !user_range_valid((uintptr_t)frame->rsi, (size_t)max_sz)) {
                ret = ERR_FAULT;
                break;
            }
            if (copy_cstr_from_user(path, sizeof(path), (uintptr_t)frame->rdi) != 0) {
                ret = ERR_FAULT;
                break;
            }
            unsigned char kbuf[256];
            size_t want = (size_t)max_sz > sizeof(kbuf) ? sizeof(kbuf) : (size_t)max_sz;
            int n = fs_read_file(path, kbuf, (int)want);
            if (n > 0 && copy_to_user((void *)(uintptr_t)frame->rsi, kbuf, (size_t)n) != 0) {
                ret = ERR_FAULT;
                break;
            }
            ret = (long)n;
            break;
        }

        case SYS_WRITE_FILE: {
            char path[128];
            int sz = (int)frame->rdx;
            if (sz < 0 || !user_range_valid((uintptr_t)frame->rsi, (size_t)sz)) {
                ret = ERR_FAULT;
                break;
            }
            if (copy_cstr_from_user(path, sizeof(path), (uintptr_t)frame->rdi) != 0) {
                ret = ERR_FAULT;
                break;
            }
            unsigned char kbuf[256];
            size_t chunk = (size_t)sz > sizeof(kbuf) ? sizeof(kbuf) : (size_t)sz;
            if (chunk > 0 && copy_from_user(kbuf, (const void *)(uintptr_t)frame->rsi, chunk) != 0) {
                ret = ERR_FAULT;
                break;
            }
            ret = (long)fs_write_file(path, kbuf, (int)chunk);
            break;
        }

        case SYS_IPC_SEND: {
            size_t len = (size_t)frame->rcx;
            if (len > IPC_MSG_MAX_BYTES) {
                ret = ERR_INVAL;
                break;
            }
            uint8_t kmsg[IPC_MSG_MAX_BYTES];
            if (len > 0) {
                if (!user_range_valid((uintptr_t)frame->rdx, len) ||
                    copy_from_user(kmsg, (const void *)(uintptr_t)frame->rdx, len) != 0) {
                    ret = ERR_FAULT;
                    break;
                }
            }
            ret = (long)ipc_send((int)frame->rdi, 1, (uint32_t)frame->rsi, kmsg, len);
            break;
        }

        case SYS_IPC_RECV: {
            ipc_msg_t kmsg;
            if (!user_range_valid((uintptr_t)frame->rsi, sizeof(ipc_msg_t))) {
                ret = ERR_FAULT;
                break;
            }
            long rc = ipc_recv((int)frame->rdi, &kmsg);
            if (rc >= 0 && copy_to_user((void *)(uintptr_t)frame->rsi, &kmsg, sizeof(ipc_msg_t)) != 0) {
                ret = ERR_FAULT;
                break;
            }
            ret = rc;
            break;
        }

        default:
            terminal_print("[Syscall] Unknown syscall number.\n");
            ret = ERR_NOSYS;
            break;
    }

out:
    frame->rax = (uint64_t)ret;
    return ret;
}
