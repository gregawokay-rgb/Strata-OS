#ifndef STRATA_VTX_H
#define STRATA_VTX_H

#include <stdint.h>

#define VTX_GUEST_RAM_PAGES 64
#define VTX_PAGE_SIZE       4096ULL

typedef struct {
    int has_cpuid_vmx;
    int feature_ctrl_locked;
    int vmx_outside_smx;
    uint64_t cr0_fixed0;
    uint64_t cr0_fixed1;
    uint64_t cr4_fixed0;
    uint64_t cr4_fixed1;
    uint32_t vmcs_rev_id;
} StrataVtxCaps;

typedef struct {
    uint64_t vmxon_addr;
    uint64_t vmcs_addr;
    uint64_t eptp;
    uint64_t guest_ram_base;
    uint64_t guest_ram_bytes;
    uint64_t guest_ram_allocated;
    uint64_t host_stack_top;
    int allocated;
} StrataVmResources;

void strata_vtx_probe(StrataVtxCaps *out);
void strata_vtx_print_report(void);
int strata_vtx_alloc_vm_resources(StrataVmResources *out, uint64_t guest_ram_bytes);
uint64_t strata_vtx_alloc_guest_page(StrataVmResources *res, uint64_t gpa_hint);
void strata_vtx_free_vm_resources(StrataVmResources *res);
void strata_vtx_print_resources(const StrataVmResources *res);

int strata_vtx_run_vm_loop(StrataVmResources *res, const uint8_t *code, uint64_t code_len, uint64_t max_exits);

void strata_vtx_dump_vmcs_state(const StrataVmResources *res);

#endif
