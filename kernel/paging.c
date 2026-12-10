#include "../include/paging.h"

__attribute__((aligned(4096))) static unsigned long long pml4_table[512];
__attribute__((aligned(4096))) static unsigned long long pdpt_table[512];
__attribute__((aligned(4096))) static unsigned long long pd_tables[4][512];

void paging_init(unsigned int fb_addr) {
    (void)fb_addr;

    for (int i = 0; i < 512; i++) {
        pml4_table[i] = 0;
        pdpt_table[i] = 0;
    }

    pml4_table[0] = ((unsigned long long)pdpt_table) | 0x3ULL;

    for (int i = 0; i < 4; i++) {
        pdpt_table[i] = ((unsigned long long)pd_tables[i]) | 0x3ULL;
    }

    for (int pd = 0; pd < 4; pd++) {
        for (int i = 0; i < 512; i++) {
            unsigned long long physical_addr =
                ((unsigned long long)pd * 0x40000000ULL) +
                ((unsigned long long)i * 0x200000ULL);
            pd_tables[pd][i] = physical_addr | 0x83ULL;
        }
    }

    __asm__ __volatile__("mov %0, %%cr3" : : "r"((unsigned long long)pml4_table) : "memory");
}
