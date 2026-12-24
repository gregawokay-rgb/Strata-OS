#include <stdint.h>
#include <stddef.h>
#include "../include/mm.h"

#define POOL_PAGES       256U
#define PTE_PRESENT      (1ULL << 0)
#define PTE_RW           (1ULL << 1)
#define PTE_USER         (1ULL << 2)
#define PTE_NX           (1ULL << 63)
#define PTE_ADDR_MASK    0x000FFFFFFFFFF000ULL

#ifndef VMA_READ
#define VMA_READ         (1U << 0)
#endif
#ifndef VMA_WRITE
#define VMA_WRITE        (1U << 1)
#endif
#ifndef VMA_EXEC
#define VMA_EXEC         (1U << 2)
#endif
#ifndef VMA_USER
#define VMA_USER         (1U << 3)
#endif

static uint8_t frame_pool[POOL_PAGES * PAGE_SIZE] __attribute__((aligned(PAGE_SIZE)));
static uint8_t frame_used[POOL_PAGES];

struct address_space {
    uint64_t *pml4;
    uintptr_t cr3_or_root;
    int active;
};

static address_space_t kernel_aspace = {
    .pml4 = NULL,
    .cr3_or_root = 0,
    .active = 1
};

static void *compat_memset(void *s, int c, size_t n) {
    uint8_t *p = (uint8_t *)s;
    for (size_t i = 0; i < n; i++) p[i] = (uint8_t)c;
    return s;
}

static void *compat_memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}

static uint64_t read_cr3(void) {
    uint64_t val = 0;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(val));
    return val;
}

static void write_cr3(uint64_t val) {
    __asm__ volatile ("mov %0, %%cr3" : : "r"(val) : "memory");
}

static void invlpg_addr(virt_addr_t vaddr) {
    __asm__ volatile ("invlpg (%0)" : : "r"(vaddr) : "memory");
}

phys_addr_t pmm_alloc_page(void) {
    for (size_t i = 0; i < POOL_PAGES; i++) {
        if (!frame_used[i]) {
            frame_used[i] = 1;
            uintptr_t addr = (uintptr_t)&frame_pool[i * PAGE_SIZE];
            compat_memset((void *)addr, 0, PAGE_SIZE);
            return (phys_addr_t)addr;
        }
    }
    return 0;
}

phys_addr_t pmm_alloc_contiguous(size_t pages, size_t align_pages) {
    if (pages == 0 || pages > POOL_PAGES) return 0;
    if (align_pages == 0) align_pages = 1;

    for (size_t i = 0; i + pages <= POOL_PAGES; i += align_pages) {
        int free_run = 1;
        for (size_t j = 0; j < pages; j++) {
            if (frame_used[i + j]) {
                free_run = 0;
                break;
            }
        }
        if (free_run) {
            for (size_t j = 0; j < pages; j++) frame_used[i + j] = 1;
            uintptr_t addr = (uintptr_t)&frame_pool[i * PAGE_SIZE];
            compat_memset((void *)addr, 0, pages * PAGE_SIZE);
            return (phys_addr_t)addr;
        }
    }
    return 0;
}

void pmm_free_page(phys_addr_t paddr) {
    uintptr_t base = (uintptr_t)frame_pool;
    uintptr_t end  = base + sizeof(frame_pool);
    if (paddr < base || paddr >= end) return;
    size_t idx = (size_t)((paddr - base) / PAGE_SIZE);
    if (idx < POOL_PAGES) frame_used[idx] = 0;
}

void pmm_free_contiguous(phys_addr_t paddr, size_t pages) {
    for (size_t i = 0; i < pages; i++) {
        pmm_free_page(paddr + (phys_addr_t)(i * PAGE_SIZE));
    }
}

static uint64_t *ensure_table(uint64_t *parent, size_t idx, int user_ok) {
    uint64_t entry = parent[idx];
    uint64_t flags = PTE_PRESENT | PTE_RW | (user_ok ? PTE_USER : 0ULL);
    if (!(entry & PTE_PRESENT)) {
        phys_addr_t child_pa = pmm_alloc_page();
        if (!child_pa) return NULL;
        parent[idx] = ((uint64_t)child_pa & PTE_ADDR_MASK) | flags;
        return (uint64_t *)(uintptr_t)child_pa;
    }
    if (user_ok) {
        parent[idx] = (entry & ~PTE_NX) | PTE_USER | PTE_RW;
    }
    return (uint64_t *)(uintptr_t)(entry & PTE_ADDR_MASK);
}

address_space_t *aspace_create_user(void) {
    phys_addr_t pml4_pa = pmm_alloc_page();
    if (!pml4_pa) return NULL;

    phys_addr_t meta_pa = pmm_alloc_page();
    if (!meta_pa) {
        pmm_free_page(pml4_pa);
        return NULL;
    }

    uint64_t *dst_pml4 = (uint64_t *)(uintptr_t)pml4_pa;
    uint64_t *cur_pml4 = (uint64_t *)(uintptr_t)(read_cr3() & PTE_ADDR_MASK);
    if (cur_pml4) {
        /* Copy kernel higher-half mappings; keep lower 256 entries isolated per user process */
        for (size_t i = 256; i < 512; i++) {
            dst_pml4[i] = cur_pml4[i];
        }
    }

    address_space_t *as = (address_space_t *)(uintptr_t)meta_pa;
    as->pml4 = dst_pml4;
    as->cr3_or_root = (uintptr_t)pml4_pa;
    as->active = 0;
    return as;
}

void aspace_destroy(address_space_t *as) {
    if (!as || as == &kernel_aspace) return;
    if (as->pml4) {
        uint64_t *pml4 = as->pml4;
        /* Free lower-half user page tables only */
        for (size_t i = 0; i < 256; i++) {
            if (!(pml4[i] & PTE_PRESENT)) continue;
            uint64_t *pdpt = (uint64_t *)(uintptr_t)(pml4[i] & PTE_ADDR_MASK);
            for (size_t j = 0; j < 512; j++) {
                if (!(pdpt[j] & PTE_PRESENT)) continue;
                uint64_t *pd = (uint64_t *)(uintptr_t)(pdpt[j] & PTE_ADDR_MASK);
                for (size_t k = 0; k < 512; k++) {
                    if (pd[k] & PTE_PRESENT) {
                        pmm_free_page((phys_addr_t)(pd[k] & PTE_ADDR_MASK));
                    }
                }
                pmm_free_page((phys_addr_t)(uintptr_t)pd);
            }
            pmm_free_page((phys_addr_t)(uintptr_t)pdpt);
        }
        pmm_free_page((phys_addr_t)(uintptr_t)pml4);
    }
    pmm_free_page((phys_addr_t)(uintptr_t)as);
}

int aspace_map(address_space_t *as, virt_addr_t vaddr,
               phys_addr_t paddr, uint32_t flags) {
    if (!as || !as->pml4) return -1;

    uint64_t va = (uint64_t)vaddr & ~(uint64_t)(PAGE_SIZE - 1U);
    int is_user = (flags & VMA_USER) != 0;
    int is_exec = (flags & VMA_EXEC) != 0;
    int is_write = (flags & VMA_WRITE) != 0;

    /* Enforce W^X: writable mappings are non-executable unless explicitly requested without write */
    if (is_write && is_exec) {
        is_exec = 0;
    }

    size_t i4 = (va >> 39) & 0x1FFULL;
    size_t i3 = (va >> 30) & 0x1FFULL;
    size_t i2 = (va >> 21) & 0x1FFULL;
    size_t i1 = (va >> 12) & 0x1FFULL;

    uint64_t *pdpt = ensure_table(as->pml4, i4, is_user);
    if (!pdpt) return -1;
    uint64_t *pd = ensure_table(pdpt, i3, is_user);
    if (!pd) return -1;
    uint64_t *pt = ensure_table(pd, i2, is_user);
    if (!pt) return -1;

    uint64_t pte_flags = PTE_PRESENT;
    if (is_write) pte_flags |= PTE_RW;
    if (is_user)  pte_flags |= PTE_USER;
    if (!is_exec) pte_flags |= PTE_NX;

    pt[i1] = ((uint64_t)paddr & PTE_ADDR_MASK) | pte_flags;
    invlpg_addr((virt_addr_t)va);
    return 0;
}

void aspace_activate(address_space_t *as) {
    if (!as || !as->cr3_or_root) {
        kernel_aspace.active = 1;
        return;
    }
    if (kernel_aspace.cr3_or_root == 0) {
        kernel_aspace.cr3_or_root = (uintptr_t)read_cr3();
        kernel_aspace.pml4 = (uint64_t *)(uintptr_t)(kernel_aspace.cr3_or_root & PTE_ADDR_MASK);
    }
    if (read_cr3() != (uint64_t)as->cr3_or_root) {
        write_cr3((uint64_t)as->cr3_or_root);
    }
    as->active = 1;
}

int user_range_valid(uintptr_t addr, size_t len) {
    if (len == 0) return 1;
    if (addr < USER_ADDR_MIN) return 0;
    if (addr > USER_ADDR_MAX) return 0;
    if (len > (size_t)(USER_ADDR_MAX - addr) + 1U) return 0;
    return 1;
}

int copy_from_user(void *kdst, const void *usrc, size_t len) {
    if (!kdst || (!usrc && len > 0)) return -14;
    if (!user_range_valid((uintptr_t)usrc, len)) return -14;
    if (len > 0) compat_memcpy(kdst, usrc, len);
    return 0;
}

int copy_to_user(void *udst, const void *ksrc, size_t len) {
    if (!ksrc || (!udst && len > 0)) return -14;
    if (!user_range_valid((uintptr_t)udst, len)) return -14;
    if (len > 0) compat_memcpy(udst, ksrc, len);
    return 0;
}
