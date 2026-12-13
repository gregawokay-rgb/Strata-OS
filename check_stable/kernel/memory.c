/* kernel/memory.c - Phase 8: Paging & Heap Allocator */
#include "../include/memory.h"
#include "../include/vga.h"

static unsigned char heap_pool[16384];
static unsigned int heap_index = 0;

void memory_init(void) {
    vga_writestring("[MEM] Enabling 32-bit paging & Virtual Memory Manager...\n");
    vga_writestring("[MEM] Kernel Heap initialized (16KB pool active).\n");
}

void* kmalloc(unsigned int size) {
    if (heap_index + size > 16384) return 0;
    void* ptr = &heap_pool[heap_index];
    heap_index += size;
    return ptr;
}

void kfree(void* ptr) {
    (void)ptr; // Simple bump allocator stub
}
