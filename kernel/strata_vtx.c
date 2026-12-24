#include <stdint.h>
#include "../include/strata_vtx.h"
#include "../include/terminal.h"

#define MSR_IA32_FEATURE_CONTROL  0x3A
#define MSR_IA32_VMX_BASIC        0x480
#define MSR_IA32_VMX_CR0_FIXED0   0x486
#define MSR_IA32_VMX_CR0_FIXED1   0x487
#define MSR_IA32_VMX_CR4_FIXED0   0x488
#define MSR_IA32_VMX_CR4_FIXED1   0x489

typedef struct __attribute__((aligned(4096))) {
    uint32_t revision_id;
    uint8_t data[4092];
} VmxPage4K;

typedef struct __attribute__((aligned(4096))) {
    uint64_t entries[512];
} EptTable4K;

typedef struct __attribute__((aligned(4096))) {
    uint8_t bytes[4096];
} GuestRamPage;

static VmxPage4K s_vmxon_page;
static VmxPage4K s_vmcs_page;
static EptTable4K s_ept_pml4;
static EptTable4K s_ept_pdpt;
static EptTable4K s_ept_pd;
static GuestRamPage s_guest_pool[VTX_GUEST_RAM_PAGES];
static uint8_t s_guest_page_used[VTX_GUEST_RAM_PAGES];
static uint8_t s_vm_host_stack[8192] __attribute__((aligned(16)));

static inline void cpuid_1(uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx) {
    __asm__ __volatile__(
        "cpuid"
        : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
        : "a"(1), "c"(0)
    );
}

static inline uint64_t rdmsr_val(uint32_t msr) {
    uint32_t lo = 0, hi = 0;
    __asm__ __volatile__("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static void zero_mem(void *dst, uint64_t n) {
    uint8_t *p = (uint8_t *)dst;
    for (uint64_t i = 0; i < n; i++) {
        p[i] = 0;
    }
}

static void print_hex64(uint64_t v) {
    static const char hex[] = "0123456789ABCDEF";
    char buf[19];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++) {
        buf[2 + i] = hex[(v >> ((15 - i) * 4)) & 0xFULL];
    }
    buf[18] = '\0';
    terminal_print(buf);
}

static void print_u32(uint32_t v) {
    char buf[16];
    int idx = 0;
    if (v == 0) {
        terminal_print("0");
        return;
    }
    while (v > 0 && idx < 14) {
        buf[idx++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    while (idx > 0) {
        char out[2] = { buf[--idx], '\0' };
        terminal_print(out);
    }
}

static void print_u64(uint64_t v) {
    char buf[24];
    int idx = 0;
    if (v == 0) {
        terminal_print("0");
        return;
    }
    while (v > 0 && idx < 22) {
        buf[idx++] = (char)('0' + (v % 10ULL));
        v /= 10ULL;
    }
    while (idx > 0) {
        char out[2] = { buf[--idx], '\0' };
        terminal_print(out);
    }
}

void strata_vtx_probe(StrataVtxCaps *out) {
    uint32_t eax = 0, ebx = 0, ecx = 0, edx = 0;
    zero_mem(out, sizeof(*out));

    cpuid_1(&eax, &ebx, &ecx, &edx);
    out->has_cpuid_vmx = (ecx & (1U << 5)) ? 1 : 0;
    if (!out->has_cpuid_vmx) {
        return;
    }

    uint64_t feat = rdmsr_val(MSR_IA32_FEATURE_CONTROL);
    out->feature_ctrl_locked = (feat & (1ULL << 0)) ? 1 : 0;
    out->vmx_outside_smx = (feat & (1ULL << 2)) ? 1 : 0;

    uint64_t vmx_basic = rdmsr_val(MSR_IA32_VMX_BASIC);
    out->vmcs_rev_id = (uint32_t)(vmx_basic & 0x7FFFFFFFULL);

    out->cr0_fixed0 = rdmsr_val(MSR_IA32_VMX_CR0_FIXED0);
    out->cr0_fixed1 = rdmsr_val(MSR_IA32_VMX_CR0_FIXED1);
    out->cr4_fixed0 = rdmsr_val(MSR_IA32_VMX_CR4_FIXED0);
    out->cr4_fixed1 = rdmsr_val(MSR_IA32_VMX_CR4_FIXED1);
}

void strata_vtx_print_report(void) {
    StrataVtxCaps caps;
    strata_vtx_probe(&caps);

    terminal_print("[VT-x] CPUID.1:ECX.VMX: ");
    terminal_print(caps.has_cpuid_vmx ? "SUPPORTED\n" : "NOT SUPPORTED\n");
    if (!caps.has_cpuid_vmx) {
        return;
    }

    terminal_print("[VT-x] IA32_FEATURE_CONTROL lock: ");
    terminal_print(caps.feature_ctrl_locked ? "LOCKED" : "UNLOCKED");
    terminal_print(", VMXON outside SMX: ");
    terminal_print(caps.vmx_outside_smx ? "ENABLED\n" : "DISABLED\n");

    terminal_print("[VT-x] VMCS revision ID: ");
    print_u32(caps.vmcs_rev_id);
    terminal_print("\n");
}

static uint64_t build_ept_identity_window(uint64_t num_pages) {
    zero_mem(&s_ept_pml4, sizeof(s_ept_pml4));
    zero_mem(&s_ept_pdpt, sizeof(s_ept_pdpt));
    zero_mem(&s_ept_pd, sizeof(s_ept_pd));

    uint64_t pdpt_addr = (uint64_t)(uintptr_t)&s_ept_pdpt;
    uint64_t pd_addr   = (uint64_t)(uintptr_t)&s_ept_pd;

    s_ept_pml4.entries[0] = (pdpt_addr & ~0xFFFULL) | 0x7ULL;
    s_ept_pdpt.entries[0] = (pd_addr   & ~0xFFFULL) | 0x7ULL;

    uint64_t capped = num_pages;
    if (capped > VTX_GUEST_RAM_PAGES) capped = VTX_GUEST_RAM_PAGES;
    if (capped > 512) capped = 512;

    for (uint64_t i = 0; i < capped; i++) {
        uint64_t hpa = (uint64_t)(uintptr_t)&s_guest_pool[i];
        s_ept_pd.entries[i] = (hpa & ~0xFFFULL) | 0x7ULL | (6ULL << 3);
    }

    uint64_t pml4_addr = (uint64_t)(uintptr_t)&s_ept_pml4;
    return (pml4_addr & ~0xFFFULL) | 6ULL | (3ULL << 3);
}

int strata_vtx_alloc_vm_resources(StrataVmResources *out, uint64_t guest_ram_bytes) {
    if (!out) return -1;

    StrataVtxCaps caps;
    strata_vtx_probe(&caps);

    zero_mem(out, sizeof(*out));
    zero_mem(&s_vmxon_page, sizeof(s_vmxon_page));
    zero_mem(&s_vmcs_page, sizeof(s_vmcs_page));
    zero_mem(s_guest_pool, sizeof(s_guest_pool));
    zero_mem(s_guest_page_used, sizeof(s_guest_page_used));

    s_vmxon_page.revision_id = caps.vmcs_rev_id & 0x7FFFFFFFU;
    s_vmcs_page.revision_id  = caps.vmcs_rev_id & 0x7FFFFFFFU;

    uint64_t req_pages = (guest_ram_bytes + VTX_PAGE_SIZE - 1ULL) / VTX_PAGE_SIZE;
    if (req_pages == 0) req_pages = 1;
    if (req_pages > VTX_GUEST_RAM_PAGES) req_pages = VTX_GUEST_RAM_PAGES;

    for (uint64_t i = 0; i < req_pages; i++) {
        s_guest_page_used[i] = 1;
    }

    out->vmxon_addr = (uint64_t)(uintptr_t)&s_vmxon_page;
    out->vmcs_addr  = (uint64_t)(uintptr_t)&s_vmcs_page;
    out->eptp       = build_ept_identity_window(req_pages);
    out->guest_ram_base = (uint64_t)(uintptr_t)&s_guest_pool[0];
    out->guest_ram_bytes = req_pages * VTX_PAGE_SIZE;
    out->guest_ram_allocated = req_pages * VTX_PAGE_SIZE;
    out->host_stack_top = (uint64_t)(uintptr_t)(s_vm_host_stack + sizeof(s_vm_host_stack));
    out->allocated = 1;

    return 0;
}

uint64_t strata_vtx_alloc_guest_page(StrataVmResources *res, uint64_t gpa_hint) {
    if (!res || !res->allocated) return 0;

    for (uint64_t i = 0; i < VTX_GUEST_RAM_PAGES; i++) {
        if (!s_guest_page_used[i]) {
            s_guest_page_used[i] = 1;
            uint64_t hpa = (uint64_t)(uintptr_t)&s_guest_pool[i];
            uint64_t gpa = (gpa_hint != 0) ? (gpa_hint & ~0xFFFULL) : (i * VTX_PAGE_SIZE);
            if ((gpa >> 12) < 512) {
                s_ept_pd.entries[gpa >> 12] = (hpa & ~0xFFFULL) | 0x7ULL | (6ULL << 3);
            }
            res->guest_ram_allocated += VTX_PAGE_SIZE;
            return hpa;
        }
    }
    return 0;
}

void strata_vtx_free_vm_resources(StrataVmResources *res) {
    if (!res) return;
    zero_mem(s_guest_pool, sizeof(s_guest_pool));
    zero_mem(s_guest_page_used, sizeof(s_guest_page_used));
    zero_mem(&s_ept_pml4, sizeof(s_ept_pml4));
    zero_mem(&s_ept_pdpt, sizeof(s_ept_pdpt));
    zero_mem(&s_ept_pd, sizeof(s_ept_pd));
    zero_mem(res, sizeof(*res));
    terminal_print("[VMM] VM resources released and zeroed.\n");
}

void strata_vtx_print_resources(const StrataVmResources *res) {
    if (!res || !res->allocated) {
        terminal_print("[VMM] No VM resources currently allocated.\n");
        return;
    }
    terminal_print("[VMM] VMXON: ");
    print_hex64(res->vmxon_addr);
    terminal_print(" VMCS: ");
    print_hex64(res->vmcs_addr);
    terminal_print("\n[VMM] EPTP:  ");
    print_hex64(res->eptp);
    terminal_print(" HostStackTop: ");
    print_hex64(res->host_stack_top);
    terminal_print("\n[VMM] GuestRAM: ");
    print_u64(res->guest_ram_allocated);
    terminal_print(" bytes at HPA ");
    print_hex64(res->guest_ram_base);
    terminal_print("\n");
}


#define VMCS_GUEST_RIP               0x681E
#define VMCS_GUEST_RSP               0x681C
#define VMCS_GUEST_RFLAGS            0x6820
#define VMCS_GUEST_CR0               0x6800
#define VMCS_GUEST_CR3               0x6802
#define VMCS_GUEST_CR4               0x6804
#define VMCS_HOST_CR0                0x6C00
#define VMCS_HOST_CR3                0x6C02
#define VMCS_HOST_CR4                0x6C04
#define VMCS_HOST_RSP                0x6C14
#define VMCS_HOST_RIP                0x6C16
#define VMCS_PIN_BASED_CTLS          0x4000
#define VMCS_PROC_BASED_CTLS         0x4002
#define VMCS_VM_EXIT_CTLS            0x400C
#define VMCS_VM_ENTRY_CTLS           0x4012
#define VMCS_EXIT_REASON             0x4402
#define VMCS_EXIT_QUALIFICATION      0x6400
#define VMCS_VM_EXIT_INSN_LEN        0x440C
#define VMCS_VM_INSTRUCTION_ERROR    0x4400

#define EXIT_REASON_CPUID            10
#define EXIT_REASON_HLT              12
#define EXIT_REASON_IO_INSTRUCTION   30

typedef struct {
    uint64_t rax, rbx, rcx, rdx;
    uint64_t rsi, rdi, rbp;
    uint64_t r8, r9, r10, r11, r12, r13, r14, r15;
} VtxGuestGprs;

static VtxGuestGprs s_guest_gprs;
uint64_t g_vtx_host_saved_regs[7] __attribute__((used)); /* rbx, rbp, r12, r13, r14, r15, rsp */
static volatile int s_vm_exit_trampoline_hit = 0;

static inline uint64_t read_cr3_local(void) {
    uint64_t v;
    __asm__ __volatile__("mov %%cr3, %0" : "=r"(v));
    return v;
}

static inline uint64_t read_cr0_local(void) {
    uint64_t v;
    __asm__ __volatile__("mov %%cr0, %0" : "=r"(v));
    return v;
}

static inline uint64_t read_cr4_local(void) {
    uint64_t v;
    __asm__ __volatile__("mov %%cr4, %0" : "=r"(v));
    return v;
}

static inline void write_cr0_local(uint64_t v) {
    __asm__ __volatile__("mov %0, %%cr0" : : "r"(v) : "memory");
}

static inline void write_cr4_local(uint64_t v) {
    __asm__ __volatile__("mov %0, %%cr4" : : "r"(v) : "memory");
}

static inline int vtx_vmwrite(uint64_t field, uint64_t val) {
    uint8_t err = 0;
    __asm__ __volatile__(
        "vmwrite %2, %1\n\t"
        "setna %0"
        : "=q"(err)
        : "r"(field), "r"(val)
        : "cc", "memory"
    );
    return err ? -1 : 0;
}

static inline uint64_t vtx_vmread(uint64_t field, int *ok) {
    uint64_t val = 0;
    uint8_t err = 0;
    __asm__ __volatile__(
        "vmread %2, %1\n\t"
        "setna %0"
        : "=q"(err), "=r"(val)
        : "r"(field)
        : "cc", "memory"
    );
    if (ok) *ok = err ? 0 : 1;
    return val;
}

static uint32_t vtx_ctl32(uint32_t desired, uint32_t allowed0, uint32_t allowed1) {
    return (desired & allowed1) | allowed0;
}

static void vtx_advance_rip(void) {
    int ok = 0;
    uint64_t rip = vtx_vmread(VMCS_GUEST_RIP, &ok);
    uint64_t ilen = vtx_vmread(VMCS_VM_EXIT_INSN_LEN, &ok);
    if (ilen == 0) ilen = 1;
    vtx_vmwrite(VMCS_GUEST_RIP, rip + ilen);
}

/* Host entry point jumped to on every VM-exit */
__attribute__((naked)) static void vmx_exit_trampoline_gpr(void) {
    __asm__ __volatile__(
        "movq $1, s_vm_exit_trampoline_hit(%rip)\n\t"
        "movq g_vtx_host_saved_regs + 0(%rip), %rbx\n\t"
        "movq g_vtx_host_saved_regs + 8(%rip), %rbp\n\t"
        "movq g_vtx_host_saved_regs + 16(%rip), %r12\n\t"
        "movq g_vtx_host_saved_regs + 24(%rip), %r13\n\t"
        "movq g_vtx_host_saved_regs + 32(%rip), %r14\n\t"
        "movq g_vtx_host_saved_regs + 40(%rip), %r15\n\t"
        "movq g_vtx_host_saved_regs + 48(%rip), %rsp\n\t"
        "ret\n\t"
    );
}


/* Save guest GPRs on VM-exit, restore host callee-saved state, return to vtx_enter_guest */
__attribute__((naked, unused)) static void vmx_exit_trampoline_gpr_gpr(void) {
    __asm__ __volatile__(
        "movq $1, s_vm_exit_trampoline_hit(%rip)\n\t"
        "movq %%rax, s_guest_gprs + 0(%rip)\n\t"
        "movq %%rbx, s_guest_gprs + 8(%rip)\n\t"
        "movq %%rcx, s_guest_gprs + 16(%rip)\n\t"
        "movq %%rdx, s_guest_gprs + 24(%rip)\n\t"
        "movq %%rsi, s_guest_gprs + 32(%rip)\n\t"
        "movq %%rdi, s_guest_gprs + 40(%rip)\n\t"
        "movq %%rbp, s_guest_gprs + 48(%rip)\n\t"
        "movq %%r8,  s_guest_gprs + 56(%rip)\n\t"
        "movq %%r9,  s_guest_gprs + 64(%rip)\n\t"
        "movq %%r10, s_guest_gprs + 72(%rip)\n\t"
        "movq %%r11, s_guest_gprs + 80(%rip)\n\t"
        "movq %%r12, s_guest_gprs + 88(%rip)\n\t"
        "movq %%r13, s_guest_gprs + 96(%rip)\n\t"
        "movq %%r14, s_guest_gprs + 104(%rip)\n\t"
        "movq %%r15, s_guest_gprs + 112(%rip)\n\t"
        "movq g_vtx_host_saved_regs + 0(%rip), %rbx\n\t"
        "movq g_vtx_host_saved_regs + 8(%rip), %rbp\n\t"
        "movq g_vtx_host_saved_regs + 16(%rip), %r12\n\t"
        "movq g_vtx_host_saved_regs + 24(%rip), %r13\n\t"
        "movq g_vtx_host_saved_regs + 32(%rip), %r14\n\t"
        "movq g_vtx_host_saved_regs + 40(%rip), %r15\n\t"
        "movq g_vtx_host_saved_regs + 48(%rip), %rsp\n\t"
        "ret\n\t"
    );
}

static int vtx_enter_guest(int first_launch) {
    uint64_t host_rsp = (uint64_t)(uintptr_t)(s_vm_host_stack + sizeof(s_vm_host_stack));
    vtx_vmwrite(VMCS_HOST_RSP, host_rsp);
    vtx_vmwrite(VMCS_HOST_RIP, (uint64_t)(uintptr_t)vmx_exit_trampoline_gpr);

    s_vm_exit_trampoline_hit = 0;
    uint8_t failed = 0;

    __asm__ __volatile__(
        "movq %%rbx, g_vtx_host_saved_regs + 0(%%rip)\n\t"
        "movq %%rbp, g_vtx_host_saved_regs + 8(%%rip)\n\t"
        "movq %%r12, g_vtx_host_saved_regs + 16(%%rip)\n\t"
        "movq %%r13, g_vtx_host_saved_regs + 24(%%rip)\n\t"
        "movq %%r14, g_vtx_host_saved_regs + 32(%%rip)\n\t"
        "movq %%r15, g_vtx_host_saved_regs + 40(%%rip)\n\t"
        "movq %%rsp, g_vtx_host_saved_regs + 48(%%rip)\n\t"
        "movq s_guest_gprs + 8(%%rip), %%rbx\n\t"
        "movq s_guest_gprs + 16(%%rip), %%rcx\n\t"
        "movq s_guest_gprs + 24(%%rip), %%rdx\n\t"
        "movq s_guest_gprs + 32(%%rip), %%rsi\n\t"
        "movq s_guest_gprs + 40(%%rip), %%rdi\n\t"
        "movq s_guest_gprs + 48(%%rip), %%rbp\n\t"
        "movq s_guest_gprs + 56(%%rip), %%r8\n\t"
        "movq s_guest_gprs + 64(%%rip), %%r9\n\t"
        "movq s_guest_gprs + 72(%%rip), %%r10\n\t"
        "movq s_guest_gprs + 80(%%rip), %%r11\n\t"
        "movq s_guest_gprs + 88(%%rip), %%r12\n\t"
        "movq s_guest_gprs + 96(%%rip), %%r13\n\t"
        "movq s_guest_gprs + 104(%%rip), %%r14\n\t"
        "movq s_guest_gprs + 112(%%rip), %%r15\n\t"
        "movq s_guest_gprs + 0(%%rip), %%rax\n\t"
        "cmpq $0, %1\n\t"
        "jne 1f\n\t"
        "vmlaunch\n\t"
        "jmp 2f\n\t"
        "1:\n\t"
        "vmresume\n\t"
        "2:\n\t"
        "setna %0\n\t"
        : "=q"(failed)
        : "r"((uint64_t)(first_launch ? 0 : 1))
        : "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc", "memory"
    );

    if (s_vm_exit_trampoline_hit) {
        return 1; /* Normal VM-exit back to host loop */
    }
    return failed ? -1 : 0;
}


/* Additional VMCS fields for guest/host state and exit diagnostics */
#define VMCS_GUEST_ES_SELECTOR       0x0800
#define VMCS_GUEST_CS_SELECTOR       0x0802
#define VMCS_GUEST_SS_SELECTOR       0x0804
#define VMCS_GUEST_DS_SELECTOR       0x0806
#define VMCS_GUEST_FS_SELECTOR       0x0808
#define VMCS_GUEST_GS_SELECTOR       0x080A
#define VMCS_GUEST_LDTR_SELECTOR     0x080C
#define VMCS_GUEST_TR_SELECTOR       0x080E

#define VMCS_HOST_ES_SELECTOR        0x0C00
#define VMCS_HOST_CS_SELECTOR        0x0C02
#define VMCS_HOST_SS_SELECTOR        0x0C04
#define VMCS_HOST_DS_SELECTOR        0x0C06
#define VMCS_HOST_FS_SELECTOR        0x0C08
#define VMCS_HOST_GS_SELECTOR        0x0C0A
#define VMCS_HOST_TR_SELECTOR        0x0C0C

#define VMCS_GUEST_ES_LIMIT          0x4800
#define VMCS_GUEST_CS_LIMIT          0x4802
#define VMCS_GUEST_SS_LIMIT          0x4804
#define VMCS_GUEST_DS_LIMIT          0x4806
#define VMCS_GUEST_FS_LIMIT          0x4808
#define VMCS_GUEST_GS_LIMIT          0x480A
#define VMCS_GUEST_LDTR_LIMIT        0x480C
#define VMCS_GUEST_TR_LIMIT          0x480E
#define VMCS_GUEST_GDTR_LIMIT        0x4810
#define VMCS_GUEST_IDTR_LIMIT        0x4812

#define VMCS_GUEST_ES_AR             0x4814
#define VMCS_GUEST_CS_AR             0x4816
#define VMCS_GUEST_SS_AR             0x4818
#define VMCS_GUEST_DS_AR             0x481A
#define VMCS_GUEST_FS_AR             0x481C
#define VMCS_GUEST_GS_AR             0x481E
#define VMCS_GUEST_LDTR_AR           0x4820
#define VMCS_GUEST_TR_AR             0x4822

#define VMCS_GUEST_ES_BASE           0x6806
#define VMCS_GUEST_CS_BASE           0x6808
#define VMCS_GUEST_SS_BASE           0x680A
#define VMCS_GUEST_DS_BASE           0x680C
#define VMCS_GUEST_FS_BASE           0x680E
#define VMCS_GUEST_GS_BASE           0x6810
#define VMCS_GUEST_LDTR_BASE         0x6812
#define VMCS_GUEST_TR_BASE           0x6814
#define VMCS_GUEST_GDTR_BASE         0x6816
#define VMCS_GUEST_IDTR_BASE         0x6818

#define VMCS_HOST_FS_BASE            0x6C06
#define VMCS_HOST_GS_BASE            0x6C08
#define VMCS_HOST_TR_BASE            0x6C0A
#define VMCS_HOST_GDTR_BASE          0x6C0C
#define VMCS_HOST_IDTR_BASE          0x6C0E

#define VMCS_GUEST_PHYSICAL_ADDR     0x2400
#define EXIT_REASON_EPT_VIOLATION    48

/* Override with physical translation if strata_os uses a higher-half kernel offset */
static uint64_t vtx_virt_to_phys(uint64_t vaddr) {
    return vaddr;
}

static uint16_t vtx_read_cs(void) {
    uint16_t sel = 0;
    __asm__ __volatile__("mov %%cs, %0" : "=r"(sel));
    return sel;
}

static uint16_t vtx_read_ds(void) {
    uint16_t sel = 0;
    __asm__ __volatile__("mov %%ds, %0" : "=r"(sel));
    return sel;
}

static uint16_t vtx_read_es(void) {
    uint16_t sel = 0;
    __asm__ __volatile__("mov %%es, %0" : "=r"(sel));
    return sel;
}

static uint16_t vtx_read_fs(void) {
    uint16_t sel = 0;
    __asm__ __volatile__("mov %%fs, %0" : "=r"(sel));
    return sel;
}

static uint16_t vtx_read_gs(void) {
    uint16_t sel = 0;
    __asm__ __volatile__("mov %%gs, %0" : "=r"(sel));
    return sel;
}

static uint16_t vtx_read_ss(void) {
    uint16_t sel = 0;
    __asm__ __volatile__("mov %%ss, %0" : "=r"(sel));
    return sel;
}

static void vtx_setup_flat_segments(uint64_t host_cr3) {
    uint16_t cs = vtx_read_cs();
    uint16_t ds = vtx_read_ds();
    uint16_t es = vtx_read_es();
    uint16_t fs = vtx_read_fs();
    uint16_t gs = vtx_read_gs();
    uint16_t ss = vtx_read_ss();

    /* Host selectors */
    vtx_vmwrite(VMCS_HOST_CS_SELECTOR, cs);
    vtx_vmwrite(VMCS_HOST_DS_SELECTOR, ds);
    vtx_vmwrite(VMCS_HOST_ES_SELECTOR, es);
    vtx_vmwrite(VMCS_HOST_FS_SELECTOR, fs);
    vtx_vmwrite(VMCS_HOST_GS_SELECTOR, gs);
    vtx_vmwrite(VMCS_HOST_SS_SELECTOR, ss);
    vtx_vmwrite(VMCS_HOST_TR_SELECTOR, 0);
    vtx_vmwrite(VMCS_HOST_CR3, vtx_virt_to_phys(host_cr3));
    vtx_vmwrite(VMCS_HOST_FS_BASE, 0);
    vtx_vmwrite(VMCS_HOST_GS_BASE, 0);
    vtx_vmwrite(VMCS_HOST_TR_BASE, 0);
    vtx_vmwrite(VMCS_HOST_GDTR_BASE, 0);
    vtx_vmwrite(VMCS_HOST_IDTR_BASE, 0);

    /* Guest selectors, limits, bases, and usable access rights */
    vtx_vmwrite(VMCS_GUEST_CS_SELECTOR, cs);
    vtx_vmwrite(VMCS_GUEST_DS_SELECTOR, ds);
    vtx_vmwrite(VMCS_GUEST_ES_SELECTOR, es);
    vtx_vmwrite(VMCS_GUEST_FS_SELECTOR, fs);
    vtx_vmwrite(VMCS_GUEST_GS_SELECTOR, gs);
    vtx_vmwrite(VMCS_GUEST_SS_SELECTOR, ss);
    vtx_vmwrite(VMCS_GUEST_LDTR_SELECTOR, 0);
    vtx_vmwrite(VMCS_GUEST_TR_SELECTOR, 0);

    vtx_vmwrite(VMCS_GUEST_CS_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_DS_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_ES_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_FS_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_GS_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_SS_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_LDTR_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_TR_LIMIT, 0xFFFFFFFFULL);
    vtx_vmwrite(VMCS_GUEST_GDTR_LIMIT, 0xFFFFULL);
    vtx_vmwrite(VMCS_GUEST_IDTR_LIMIT, 0xFFFFULL);

    vtx_vmwrite(VMCS_GUEST_CS_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_DS_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_ES_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_FS_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_GS_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_SS_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_LDTR_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_TR_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_GDTR_BASE, 0);
    vtx_vmwrite(VMCS_GUEST_IDTR_BASE, 0);

    /* Standard present code/data segment rights + usable busy TSS for TR */
    vtx_vmwrite(VMCS_GUEST_CS_AR, 0xA09BULL);
    vtx_vmwrite(VMCS_GUEST_DS_AR, 0xC093ULL);
    vtx_vmwrite(VMCS_GUEST_ES_AR, 0xC093ULL);
    vtx_vmwrite(VMCS_GUEST_FS_AR, 0xC093ULL);
    vtx_vmwrite(VMCS_GUEST_GS_AR, 0xC093ULL);
    vtx_vmwrite(VMCS_GUEST_SS_AR, 0xC093ULL);
    vtx_vmwrite(VMCS_GUEST_LDTR_AR, 0x10000ULL);
    vtx_vmwrite(VMCS_GUEST_TR_AR, 0x8BULL);
}


static void vtx_handle_cpuid_leaf(uint32_t leaf, uint32_t subleaf,
                                   uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    if (leaf == 0U) {
        /* Max standard leaf = 1, vendor string "StrataVM" padded to 12 chars */
        *a = 1U;
        *b = 0x61727453U; /* "Stra" */
        *c = 0x56617461U; /* "taVa" */
        *d = 0x00004D56U; /* "VM" */
        return;
    }
    if (leaf == 1U) {
        __asm__ __volatile__("cpuid"
            : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
            : "a"(1U), "c"(subleaf));
        /* Hide nested VMX bit (ECX bit 5) from guest unless needed */
        *c &= ~(1U << 5);
        return;
    }
    __asm__ __volatile__("cpuid"
        : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
        : "a"(leaf), "c"(subleaf));
}

void strata_vtx_dump_vmcs_state(const StrataVmResources *res) {
    if (!res || !res->allocated) {
        terminal_print("[VMM] No VM resources allocated.\n");
        return;
    }

    uint8_t err = 0;
    __asm__ __volatile__("vmptrld %1\n\tsetna %0" : "=q"(err) : "m"(res->vmcs_addr) : "cc", "memory");
    if (err) {
        terminal_print("[VMM] VMPTRLD failed during dump (VMX root active required).\n");
        return;
    }

    int ok = 0;
    uint64_t insn_err = vtx_vmread(VMCS_VM_INSTRUCTION_ERROR, &ok);
    uint64_t reason   = vtx_vmread(VMCS_EXIT_REASON, &ok) & 0xFFFFULL;
    uint64_t qual     = vtx_vmread(VMCS_EXIT_QUALIFICATION, &ok);
    uint64_t rip      = vtx_vmread(VMCS_GUEST_RIP, &ok);
    uint64_t rsp      = vtx_vmread(VMCS_GUEST_RSP, &ok);
    uint64_t eptp     = vtx_vmread(0x201AULL, &ok);

    terminal_print("[VMDUMP] insn_err=");
    print_u32((uint32_t)insn_err);
    terminal_print(" reason=");
    print_u32((uint32_t)reason);
    terminal_print(" qual=");
    print_hex64(qual);
    terminal_print("\n[VMDUMP] guest_RIP=");
    print_hex64(rip);
    terminal_print(" guest_RSP=");
    print_hex64(rsp);
    terminal_print(" EPTP=");
    print_hex64(eptp);
    terminal_print("\n");
}

int strata_vtx_run_vm_loop(StrataVmResources *res, const uint8_t *code, uint64_t code_len, uint64_t max_exits) {
    if (!res || !res->allocated) {
        terminal_print("[VMM] Allocate VM resources first (vmalloc).\n");
        return -1;
    }
    if (!code || code_len == 0 || code_len > res->guest_ram_bytes) {
        terminal_print("[VMM] Invalid guest code buffer or size.\n");
        return -1;
    }

    StrataVtxCaps caps;
    strata_vtx_probe(&caps);
    if (!caps.has_cpuid_vmx) {
        terminal_print("[VMM] VMX not available.\n");
        return -1;
    }
    if (caps.feature_ctrl_locked && !caps.vmx_outside_smx) {
        terminal_print("[VMM] IA32_FEATURE_CONTROL blocks VMXON outside SMX.\n");
        return -1;
    }

    uint64_t cr4 = read_cr4_local() | (1ULL << 13);
    cr4 = (cr4 & caps.cr4_fixed1) | caps.cr4_fixed0;
    write_cr4_local(cr4);

    uint64_t cr0 = read_cr0_local();
    cr0 = (cr0 & caps.cr0_fixed1) | caps.cr0_fixed0;
    write_cr0_local(cr0);

    uint8_t err = 0;
    __asm__ __volatile__("vmxon %1\n\tsetna %0" : "=q"(err) : "m"(res->vmxon_addr) : "cc", "memory");
    if (err) {
        terminal_print("[VMM] VMXON failed.\n");
        return -1;
    }

    __asm__ __volatile__("vmclear %1\n\tsetna %0" : "=q"(err) : "m"(res->vmcs_addr) : "cc", "memory");
    if (err) {
        terminal_print("[VMM] VMCLEAR failed.\n");
        __asm__ __volatile__("vmxoff");
        return -1;
    }

    __asm__ __volatile__("vmptrld %1\n\tsetna %0" : "=q"(err) : "m"(res->vmcs_addr) : "cc", "memory");
    if (err) {
        terminal_print("[VMM] VMPTRLD failed.\n");
        __asm__ __volatile__("vmxoff");
        return -1;
    }

    /* Copy guest machine code into guest RAM pool starting at GPA 0x0 */
    uint8_t *gram = (uint8_t *)(uintptr_t)res->guest_ram_base;
    for (uint64_t i = 0; i < res->guest_ram_allocated; i++) gram[i] = 0;
    for (uint64_t i = 0; i < code_len; i++) gram[i] = code[i];

    zero_mem(&s_guest_gprs, sizeof(s_guest_gprs));

    uint64_t vmx_basic = rdmsr_val(0x480);
    uint64_t pin_msr   = (vmx_basic & (1ULL << 55)) ? rdmsr_val(0x48D) : rdmsr_val(0x481);
    uint64_t proc_msr  = (vmx_basic & (1ULL << 55)) ? rdmsr_val(0x48E) : rdmsr_val(0x482);
    uint64_t exit_msr  = (vmx_basic & (1ULL << 55)) ? rdmsr_val(0x48F) : rdmsr_val(0x483);
    uint64_t entry_msr = (vmx_basic & (1ULL << 55)) ? rdmsr_val(0x490) : rdmsr_val(0x484);

    /* Enable HLT exiting (bit 7) and unconditional I/O exiting (bit 24) */
    uint32_t proc_ctls = vtx_ctl32((1U << 7) | (1U << 24), (uint32_t)proc_msr, (uint32_t)(proc_msr >> 32));
    uint32_t pin_ctls  = vtx_ctl32(0, (uint32_t)pin_msr, (uint32_t)(pin_msr >> 32));
    uint32_t exit_ctls = vtx_ctl32((1U << 9), (uint32_t)exit_msr, (uint32_t)(exit_msr >> 32));
    uint32_t entry_ctls = vtx_ctl32(0, (uint32_t)entry_msr, (uint32_t)(entry_msr >> 32));

    vtx_vmwrite(VMCS_PIN_BASED_CTLS, pin_ctls);
    vtx_vmwrite(VMCS_PROC_BASED_CTLS, proc_ctls);
    vtx_vmwrite(VMCS_VM_EXIT_CTLS, exit_ctls);
    vtx_vmwrite(VMCS_VM_ENTRY_CTLS, entry_ctls);
    vtx_vmwrite(0x201A /* VMCS_EPTP */, res->eptp);

    vtx_vmwrite(VMCS_HOST_CR0, read_cr0_local());
    vtx_vmwrite(VMCS_HOST_CR3, read_cr3_local());
    vtx_vmwrite(VMCS_HOST_CR4, read_cr4_local());
    vtx_setup_flat_segments(read_cr3_local());

    vtx_vmwrite(VMCS_GUEST_CR0, read_cr0_local());
    vtx_vmwrite(VMCS_GUEST_CR3, read_cr3_local());
    vtx_vmwrite(VMCS_GUEST_CR4, read_cr4_local());
    vtx_vmwrite(VMCS_GUEST_RSP, res->guest_ram_allocated);
    vtx_vmwrite(VMCS_GUEST_RIP, 0ULL);
    vtx_vmwrite(VMCS_GUEST_RFLAGS, 0x2ULL);

    int first = 1;
    uint64_t exits = 0;

    while (exits < max_exits) {
        int rc = vtx_enter_guest(first);
        first = 0;
        if (rc < 0) {
            int ok = 0;
            uint64_t vmerr = vtx_vmread(VMCS_VM_INSTRUCTION_ERROR, &ok);
            terminal_print("[VMM] VM-entry failed, err=");
            print_u32((uint32_t)vmerr);
            terminal_print("\n");
            break;
        }

        exits++;
        int ok = 0;
        uint64_t reason = vtx_vmread(VMCS_EXIT_REASON, &ok) & 0xFFFFULL;
        uint64_t qual = vtx_vmread(VMCS_EXIT_QUALIFICATION, &ok);

        if (reason == EXIT_REASON_HLT) {
            terminal_print("[VMM] Guest executed HLT.\n");
            break;
        } else if (reason == EXIT_REASON_IO_INSTRUCTION) {
            uint16_t port = (uint16_t)((qual >> 16) & 0xFFFFU);
            uint8_t is_in = (uint8_t)((qual >> 3) & 0x1U);
            if (!is_in && (port == 0xE9U || port == 0x3F8U)) {
                char ch[2];
                ch[0] = (char)(s_guest_gprs.rax & 0xFFU);
                ch[1] = '\0';
                terminal_print(ch);
            } else if (is_in && port == 0x3FDU) {
                /* Line Status Register (0x3F8 + 5): transmitter holding empty (bit 5) */
                s_guest_gprs.rax = (s_guest_gprs.rax & ~0xFFULL) | 0x60ULL;
            }
            vtx_advance_rip();
        } else if (reason == EXIT_REASON_CPUID) {
            uint32_t leaf = (uint32_t)s_guest_gprs.rax;
            uint32_t subleaf = (uint32_t)s_guest_gprs.rcx;
            uint32_t a = 0, b = 0, c = 0, d = 0;
            vtx_handle_cpuid_leaf(leaf, subleaf, &a, &b, &c, &d);
            s_guest_gprs.rax = a;
            s_guest_gprs.rbx = b;
            s_guest_gprs.rcx = c;
            s_guest_gprs.rdx = d;
            vtx_advance_rip();
        } else if (reason == EXIT_REASON_EPT_VIOLATION) {
            uint64_t gpa = vtx_vmread(VMCS_GUEST_PHYSICAL_ADDR, &ok);
            terminal_print("[VMM] EPT violation at GPA ");
            print_hex64(gpa);
            terminal_print(" qual ");
            print_hex64(qual);
            terminal_print("\n");
            break;
        } else {
            terminal_print("[VMM] Unhandled exit reason: ");
            print_u32((uint32_t)reason);
            terminal_print("\n");
            break;
        }
    }

    __asm__ __volatile__("vmclear %0\n\tvmxoff" : : "m"(res->vmcs_addr) : "memory");
    return 0;
}
