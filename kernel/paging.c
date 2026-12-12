#include <stdint.h>
#include "../include/paging.h"

#define PT_POOL_PAGES 16

__attribute__((aligned(4096))) static uint64_t pml4_table[512];
__attribute__((aligned(4096))) static uint64_t pdpt_table[512];
__attribute__((aligned(4096))) static uint64_t pd_tables[4][512];
__attribute__((aligned(4096))) static uint64_t pt_pool[PT_POOL_PAGES][512];
static int pt_pool_used = 0;

static inline void invlpg_addr(uint64_t addr) {
__asm__ __volatile__("invlpg (%0)" : : "r"(addr) : "memory");
}

static uint64_t *alloc_zero_pt(void) {
if (pt_pool_used >= PT_POOL_PAGES) {
    return 0;
}
uint64_t *pt = pt_pool[pt_pool_used++];
for (int i = 0; i < 512; i++) {
    pt[i] = 0;
}
return pt;
}

void paging_init(unsigned int fb_addr) {
(void)fb_addr;
pt_pool_used = 0;

for (int i = 0; i < 512; i++) {
    pml4_table[i] = 0;
    pdpt_table[i] = 0;
}

pml4_table[0] = ((uint64_t)pdpt_table) | PTE_PRESENT | PTE_WRITABLE;

for (int i = 0; i < 4; i++) {
    pdpt_table[i] = ((uint64_t)pd_tables[i]) | PTE_PRESENT | PTE_WRITABLE;
}

for (int pd = 0; pd < 4; pd++) {
    for (int i = 0; i < 512; i++) {
        uint64_t physical_addr =
            ((uint64_t)pd * 0x40000000ULL) +
            ((uint64_t)i * 0x200000ULL);
        pd_tables[pd][i] = physical_addr | PTE_PRESENT | PTE_WRITABLE | PTE_LARGE_PAGE;
    }
}

__asm__ __volatile__("mov %0, %%cr3" : : "r"((uint64_t)pml4_table) : "memory");
}

int paging_map_page(uint64_t virt_addr, uint64_t phys_addr, uint64_t flags) {
uint64_t pml4_idx = (virt_addr >> 39) & 0x1FFULL;
uint64_t pdpt_idx = (virt_addr >> 30) & 0x1FFULL;
uint64_t pd_idx   = (virt_addr >> 21) & 0x1FFULL;
uint64_t pt_idx   = (virt_addr >> 12) & 0x1FFULL;

uint64_t walk_flags = PTE_PRESENT | PTE_WRITABLE | ((flags & PTE_USER) ? PTE_USER : 0ULL);

if (!(pml4_table[pml4_idx] & PTE_PRESENT)) {
    uint64_t *new_pdpt = alloc_zero_pt();
    if (!new_pdpt) return -1;
    pml4_table[pml4_idx] = ((uint64_t)new_pdpt) | walk_flags;
} else if (flags & PTE_USER) {
    pml4_table[pml4_idx] |= PTE_USER;
}

uint64_t *pdpt = (uint64_t *)(uintptr_t)(pml4_table[pml4_idx] & ~0xFFFULL);
if (!(pdpt[pdpt_idx] & PTE_PRESENT)) {
    uint64_t *new_pd = alloc_zero_pt();
    if (!new_pd) return -1;
    pdpt[pdpt_idx] = ((uint64_t)new_pd) | walk_flags;
} else if (flags & PTE_USER) {
    pdpt[pdpt_idx] |= PTE_USER;
}

uint64_t *pd = (uint64_t *)(uintptr_t)(pdpt[pdpt_idx] & ~0xFFFULL);
if (pd[pd_idx] & PTE_LARGE_PAGE) {
    uint64_t *new_pt = alloc_zero_pt();
    if (!new_pt) return -1;
    uint64_t base_phys = pd[pd_idx] & ~0x1FFFFFULL;
    uint64_t base_flags = (pd[pd_idx] & 0xFFFULL) & ~PTE_LARGE_PAGE;
    for (uint64_t i = 0; i < 512; i++) {
        new_pt[i] = (base_phys + i * PAGE_SIZE_4K) | base_flags | PTE_PRESENT;
    }
    pd[pd_idx] = ((uint64_t)new_pt) | walk_flags;
} else if (!(pd[pd_idx] & PTE_PRESENT)) {
    uint64_t *new_pt = alloc_zero_pt();
    if (!new_pt) return -1;
    pd[pd_idx] = ((uint64_t)new_pt) | walk_flags;
} else if (flags & PTE_USER) {
    pd[pd_idx] |= PTE_USER;
}

uint64_t *pt = (uint64_t *)(uintptr_t)(pd[pd_idx] & ~0xFFFULL);
pt[pt_idx] = (phys_addr & ~0xFFFULL) | (flags & 0xFFFULL) | PTE_PRESENT;
invlpg_addr(virt_addr);
return 0;
}

int paging_unmap_page(uint64_t virt_addr) {
uint64_t pml4_idx = (virt_addr >> 39) & 0x1FFULL;
uint64_t pdpt_idx = (virt_addr >> 30) & 0x1FFULL;
uint64_t pd_idx   = (virt_addr >> 21) & 0x1FFULL;
uint64_t pt_idx   = (virt_addr >> 12) & 0x1FFULL;

if (!(pml4_table[pml4_idx] & PTE_PRESENT)) return -1;
uint64_t *pdpt = (uint64_t *)(uintptr_t)(pml4_table[pml4_idx] & ~0xFFFULL);

if (!(pdpt[pdpt_idx] & PTE_PRESENT)) return -1;
uint64_t *pd = (uint64_t *)(uintptr_t)(pdpt[pdpt_idx] & ~0xFFFULL);

if (!(pd[pd_idx] & PTE_PRESENT) || (pd[pd_idx] & PTE_LARGE_PAGE)) return -1;
uint64_t *pt = (uint64_t *)(uintptr_t)(pd[pd_idx] & ~0xFFFULL);

pt[pt_idx] = 0;
invlpg_addr(virt_addr);
return 0;
}

int paging_virt_to_phys(uint64_t virt_addr, uint64_t *phys_out) {
if (!phys_out) return -1;

uint64_t pml4_idx = (virt_addr >> 39) & 0x1FFULL;
uint64_t pdpt_idx = (virt_addr >> 30) & 0x1FFULL;
uint64_t pd_idx   = (virt_addr >> 21) & 0x1FFULL;
uint64_t pt_idx   = (virt_addr >> 12) & 0x1FFULL;

if (!(pml4_table[pml4_idx] & PTE_PRESENT)) return -1;
uint64_t *pdpt = (uint64_t *)(uintptr_t)(pml4_table[pml4_idx] & ~0xFFFULL);

if (!(pdpt[pdpt_idx] & PTE_PRESENT)) return -1;
uint64_t *pd = (uint64_t *)(uintptr_t)(pdpt[pdpt_idx] & ~0xFFFULL);

if (!(pd[pd_idx] & PTE_PRESENT)) return -1;
if (pd[pd_idx] & PTE_LARGE_PAGE) {
    *phys_out = (pd[pd_idx] & ~0x1FFFFFULL) | (virt_addr & 0x1FFFFFULL);
    return 0;
}

uint64_t *pt = (uint64_t *)(uintptr_t)(pd[pd_idx] & ~0xFFFULL);
if (!(pt[pt_idx] & PTE_PRESENT)) return -1;

*phys_out = (pt[pt_idx] & ~0xFFFULL) | (virt_addr & 0xFFFULL);
return 0;
}

int paging_mark_user_range(uint64_t virt_start, uint64_t length, uint64_t extra_flags) {
if (length == 0ULL) return 0;
if (virt_start > UINT64_MAX - length) return -1;

uint64_t page_start = virt_start & ~(PAGE_SIZE_4K - 1ULL);
uint64_t page_end = (virt_start + length + PAGE_SIZE_4K - 1ULL) & ~(PAGE_SIZE_4K - 1ULL);

for (uint64_t addr = page_start; addr < page_end; addr += PAGE_SIZE_4K) {
    uint64_t phys = 0;
    if (paging_virt_to_phys(addr, &phys) != 0) {
        phys = addr;
    }
    uint64_t flags = PTE_PRESENT | PTE_WRITABLE | PTE_USER | (extra_flags & 0xFFFULL);
    if (paging_map_page(addr, phys, flags) != 0) {
        return -1;
    }
}
return 0;
}
