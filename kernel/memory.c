#include <stddef.h>
#include <stdint.h>
#include "../include/memory.h"
#include "../include/vga.h"

#define HEAP_SIZE 16384U
#define HEAP_ALIGN 16U

__attribute__((aligned(16))) static uint8_t heap_pool[HEAP_SIZE];
static size_t heap_index = 0;

static size_t align_up(size_t val, size_t align) {
    size_t mask = align - 1;
    return (val + mask) & ~mask;
}

void memory_init(void) {
    heap_index = 0;
    vga_writestring("[MEM] 64-bit identity paging & bump heap initialized (16KB pool).\n");
}

void* kmalloc(unsigned int size) {
    if (size == 0) return NULL;

    size_t aligned_start = align_up(heap_index, HEAP_ALIGN);
    size_t req = (size_t)size;
    size_t aligned_req = align_up(req, HEAP_ALIGN);

    if (aligned_start > HEAP_SIZE || aligned_req > HEAP_SIZE - aligned_start) {
        return NULL;
    }

    void* ptr = &heap_pool[aligned_start];
    heap_index = aligned_start + aligned_req;
    return ptr;
}

void kfree(void* ptr) {
    (void)ptr;
}
