#ifndef PAGING_H
#define PAGING_H

#include <stdint.h>

#define PAGE_SIZE_4K        4096ULL
#define PTE_PRESENT         0x001ULL
#define PTE_WRITABLE        0x002ULL
#define PTE_USER            0x004ULL
#define PTE_WRITE_THROUGH   0x008ULL
#define PTE_CACHE_DISABLE   0x010ULL
#define PTE_ACCESSED        0x020ULL
#define PTE_DIRTY           0x040ULL
#define PTE_LARGE_PAGE      0x080ULL

void paging_init(unsigned int fb_addr);
int paging_map_page(uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);
int paging_unmap_page(uint64_t virt_addr);
int paging_virt_to_phys(uint64_t virt_addr, uint64_t *phys_out);
int paging_mark_user_range(uint64_t virt_start, uint64_t length, uint64_t extra_flags);

#endif
