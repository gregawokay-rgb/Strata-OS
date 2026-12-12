#include <stddef.h>
#include <stdint.h>
#include "../include/terminal.h"
#include "../include/usermode.h"
#include "../include/syscall.h"
#include "../include/ipc.h"

#define GDT_KERNEL_CODE 0x08U
#define GDT_KERNEL_DATA 0x10U
#define GDT_USER_DATA   0x1BU /* 0x18 | 3 */
#define GDT_USER_CODE   0x23U /* 0x20 | 3 */
#define GDT_TSS_SEL     0x28U

typedef struct __attribute__((packed)) {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} gdt_entry64_t;

typedef struct __attribute__((packed)) {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
    uint32_t base_upper;
    uint32_t reserved;
} tss_desc64_t;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} gdtr64_t;

typedef struct __attribute__((packed)) {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} tss64_t;

typedef struct __attribute__((packed)) {
    gdt_entry64_t null_desc;   /* 0x00 */
    gdt_entry64_t kcode_desc;  /* 0x08 */
    gdt_entry64_t kdata_desc;  /* 0x10 */
    gdt_entry64_t udata_desc;  /* 0x18 */
    gdt_entry64_t ucode_desc;  /* 0x20 */
    tss_desc64_t  tss_desc;    /* 0x28 (16 bytes) */
} user_gdt_table_t;

static user_gdt_table_t ring3_gdt __attribute__((aligned(16)));
static tss64_t ring3_tss __attribute__((aligned(16)));
static uint8_t ring3_kernel_stack[4096] __attribute__((aligned(16)));
static uint8_t ring3_default_user_stack[4096] __attribute__((aligned(16)));
static uint8_t ring3_idle_code[8] __attribute__((aligned(16)));
static int ring3_gdt_ready = 0;

extern void schedule(void);
extern int fs_read_file(const char *filename, unsigned char *buffer, int max_size);
extern int fs_write_file(const char *filename, const unsigned char *buffer, int size);

static int is_valid_user_or_buf_ptr(uint64_t addr, uint64_t len) {
    if (addr == 0ULL) return 0;
    if (len > 0ULL && addr > UINT64_MAX - len) return 0;
    return 1;
}

static void gdt_set_seg(gdt_entry64_t *e, uint8_t access, uint8_t flags) {
    e->limit_low = 0xFFFFU;
    e->base_low = 0;
    e->base_mid = 0;
    e->access = access;
    e->granularity = (uint8_t)(0x0FU | (flags & 0xF0U));
    e->base_high = 0;
}

static void setup_ring3_gdt_and_tss(void) {
    if (ring3_gdt_ready) return;

    for (size_t i = 0; i < sizeof(ring3_tss); i++) {
        ((uint8_t *)&ring3_tss)[i] = 0;
    }
    ring3_tss.rsp0 = (uint64_t)(uintptr_t)(ring3_kernel_stack + sizeof(ring3_kernel_stack));
    ring3_tss.iomap_base = (uint16_t)sizeof(tss64_t);

    ring3_gdt.null_desc.limit_low = 0;
    ring3_gdt.null_desc.base_low = 0;
    ring3_gdt.null_desc.base_mid = 0;
    ring3_gdt.null_desc.access = 0;
    ring3_gdt.null_desc.granularity = 0;
    ring3_gdt.null_desc.base_high = 0;

    gdt_set_seg(&ring3_gdt.kcode_desc, 0x9AU, 0xA0U);
    gdt_set_seg(&ring3_gdt.kdata_desc, 0x92U, 0xC0U);
    gdt_set_seg(&ring3_gdt.udata_desc, 0xF2U, 0xC0U);
    gdt_set_seg(&ring3_gdt.ucode_desc, 0xFAU, 0xA0U);

    uint64_t tss_base = (uint64_t)(uintptr_t)&ring3_tss;
    uint32_t tss_limit = (uint32_t)(sizeof(tss64_t) - 1U);

    ring3_gdt.tss_desc.limit_low = (uint16_t)(tss_limit & 0xFFFFU);
    ring3_gdt.tss_desc.base_low = (uint16_t)(tss_base & 0xFFFFU);
    ring3_gdt.tss_desc.base_mid = (uint8_t)((tss_base >> 16) & 0xFFU);
    ring3_gdt.tss_desc.access = 0x89U;
    ring3_gdt.tss_desc.granularity = (uint8_t)((tss_limit >> 16) & 0x0FU);
    ring3_gdt.tss_desc.base_high = (uint8_t)((tss_base >> 24) & 0xFFU);
    ring3_gdt.tss_desc.base_upper = (uint32_t)((tss_base >> 32) & 0xFFFFFFFFULL);
    ring3_gdt.tss_desc.reserved = 0;

    gdtr64_t gdtr;
    gdtr.limit = (uint16_t)(sizeof(ring3_gdt) - 1U);
    gdtr.base = (uint64_t)(uintptr_t)&ring3_gdt;

    uint16_t tss_sel = (uint16_t)GDT_TSS_SEL;

    __asm__ __volatile__(
        "lgdt %0\n\t"
        "movw %1, %%ax\n\t"
        "ltr %%ax\n\t"
        :
        : "m"(gdtr), "r"(tss_sel)
        : "ax", "memory"
    );

    ring3_gdt_ready = 1;
}

void syscall_init(void) {
    setup_ring3_gdt_and_tss();
    terminal_print("[Syscall] System call dispatcher & Ring-3 GDT/TSS initialized.\n");
}

void syscall_handler(registers_t *regs) {
    if (!regs) return;

    uint64_t num = regs->rax;
    int64_t ret = -1;

    switch (num) {
        case SYS_EXIT: {
            terminal_print("[Syscall] Process requested exit.\n");
            schedule();
            ret = 0;
            break;
        }
        case SYS_WRITE: {
            uint64_t fd = regs->rdi;
            const char *buf = (const char *)(uintptr_t)regs->rsi;
            uint64_t len = regs->rdx;

            if ((fd == 1ULL || fd == 2ULL) && is_valid_user_or_buf_ptr(regs->rsi, len)) {
                char tmp[128];
                uint64_t written = 0;
                while (written < len) {
                    uint64_t chunk = len - written;
                    if (chunk > sizeof(tmp) - 1U) chunk = sizeof(tmp) - 1U;
                    for (uint64_t i = 0; i < chunk; i++) {
                        tmp[i] = buf[written + i];
                    }
                    tmp[chunk] = '\0';
                    terminal_print(tmp);
                    written += chunk;
                }
                ret = (int64_t)written;
            }
            break;
        }
        case SYS_READ: {
            if (regs->rdx == 0ULL || is_valid_user_or_buf_ptr(regs->rsi, regs->rdx)) {
                ret = 0;
            }
            break;
        }
        case SYS_YIELD: {
            schedule();
            ret = 0;
            break;
        }
        case SYS_GETPID: {
            ret = 1;
            break;
        }
        case SYS_READ_FILE: {
            const char *path = (const char *)(uintptr_t)regs->rdi;
            unsigned char *out = (unsigned char *)(uintptr_t)regs->rsi;
            int max_sz = (int)regs->rdx;
            if (path && max_sz > 0 && is_valid_user_or_buf_ptr(regs->rsi, (uint64_t)max_sz)) {
                ret = fs_read_file(path, out, max_sz);
            }
            break;
        }
        case SYS_WRITE_FILE: {
            const char *path = (const char *)(uintptr_t)regs->rdi;
            const unsigned char *in = (const unsigned char *)(uintptr_t)regs->rsi;
            int sz = (int)regs->rdx;
            if (path && sz >= 0 && is_valid_user_or_buf_ptr(regs->rsi, (uint64_t)sz)) {
                ret = fs_write_file(path, in, sz);
            }
            break;
        }
        case SYS_IPC_SEND: {
            int dest_pid = (int)regs->rdi;
            uint32_t msg_type = (uint32_t)regs->rsi;
            const void *buf = (const void *)(uintptr_t)regs->rdx;
            size_t len = (size_t)regs->rcx;
            if (len <= IPC_MSG_MAX_BYTES && (len == 0U || is_valid_user_or_buf_ptr(regs->rdx, len))) {
                ret = ipc_send(dest_pid, 1, msg_type, buf, len);
            }
            break;
        }
        case SYS_IPC_RECV: {
            int target_pid = (int)regs->rdi;
            ipc_msg_t *out_msg = (ipc_msg_t *)(uintptr_t)regs->rsi;
            if (is_valid_user_or_buf_ptr(regs->rsi, sizeof(ipc_msg_t))) {
                ret = ipc_recv(target_pid, out_msg);
            }
            break;
        }
        default: {
            terminal_print("[Syscall] Unknown syscall number.\n");
            ret = -1;
            break;
        }
    }

    regs->rax = (uint64_t)ret;
}

void usermode_enter(uint64_t entry_rip, uint64_t user_rsp) {
    if (!entry_rip || !user_rsp) return;
    setup_ring3_gdt_and_tss();
    ring3_tss.rsp0 = (uint64_t)(uintptr_t)(ring3_kernel_stack + sizeof(ring3_kernel_stack));

    uint64_t aligned_rsp = user_rsp & ~0xFULL;
    uint16_t udata_sel = (uint16_t)GDT_USER_DATA;
    uint64_t ss_val = (uint64_t)udata_sel;
    uint64_t cs_val = (uint64_t)GDT_USER_CODE;

    __asm__ __volatile__(
        "movw %0, %%ax\n\t"
        "movw %%ax, %%ds\n\t"
        "movw %%ax, %%es\n\t"
        "pushq %1\n\t"
        "pushq %2\n\t"
        "pushfq\n\t"
        "popq %%rax\n\t"
        "orq $0x200, %%rax\n\t"
        "pushq %%rax\n\t"
        "pushq %3\n\t"
        "pushq %4\n\t"
        "iretq\n\t"
        :
        : "r"(udata_sel),
          "r"(ss_val),
          "r"(aligned_rsp),
          "r"(cs_val),
          "r"(entry_rip)
        : "ax", "memory"
    );
}

void switch_to_user_mode(void) {
    /* jmp $ - 2 (EB FE) spin stub in Ring 3 */
    ring3_idle_code[0] = 0xEBU;
    ring3_idle_code[1] = 0xFEU;

    uint64_t default_rsp = (uint64_t)(uintptr_t)(ring3_default_user_stack + sizeof(ring3_default_user_stack));
    uint64_t stub_rip = (uint64_t)(uintptr_t)ring3_idle_code;

    terminal_print("[Usermode] Preparing Ring-3 transition...\n");
    usermode_enter(stub_rip, default_rsp);
}
