#ifndef STRATA_MM_H
#define STRATA_MM_H

#include <stdint.h>
#include <stddef.h>

#define PAGE_SIZE 4096U
#define PAGE_MASK (~(uintptr_t)(PAGE_SIZE - 1U))

#define VMA_READ  (1U << 0)
#define VMA_WRITE (1U << 1)
#define VMA_EXEC  (1U << 2)
#define VMA_USER  (1U << 3)

#define USER_ADDR_MIN 0x00400000ULL
#define USER_ADDR_MAX 0xBFFFFFFFULL

typedef uintptr_t phys_addr_t;
typedef uintptr_t virt_addr_t;

typedef struct address_space address_space_t;

phys_addr_t pmm_alloc_page(void);
void        pmm_free_page(phys_addr_t paddr);

address_space_t *aspace_create_user(void);
void             aspace_destroy(address_space_t *as);
int              aspace_map(address_space_t *as, virt_addr_t vaddr,
                            phys_addr_t paddr, uint32_t flags);
void             aspace_activate(address_space_t *as);

int user_range_valid(uintptr_t addr, size_t len);
int copy_from_user(void *kdst, const void *usrc, size_t len);
int copy_to_user(void *udst, const void *ksrc, size_t len);

#endif
