#include <stddef.h>
#include <stdint.h>
#include "../include/memory.h"
#include "../include/vga.h"

#define HEAP_SIZE 16384U
#define HEAP_ALIGN 16U
#define MIN_SPLIT_SIZE 32U

typedef struct heap_block {
size_t size;              /* Usable payload bytes */
int free;                 /* 1 if free, 0 if allocated */
struct heap_block *next;  /* Next block in heap */
struct heap_block *prev;  /* Previous block in heap */
} heap_block_t;

__attribute__((aligned(16))) static uint8_t heap_pool[HEAP_SIZE];
static heap_block_t *heap_head = NULL;

static size_t align_up(size_t val, size_t align) {
size_t mask = align - 1U;
return (val + mask) & ~mask;
}

static size_t block_hdr_aligned_size(void) {
return align_up(sizeof(heap_block_t), HEAP_ALIGN);
}

static void coalesce_around(heap_block_t *blk) {
size_t hdr_sz = block_hdr_aligned_size();

if (!blk || !blk->free) return;

if (blk->next && blk->next->free) {
    heap_block_t *nxt = blk->next;
    blk->size += hdr_sz + nxt->size;
    blk->next = nxt->next;
    if (blk->next) {
        blk->next->prev = blk;
    }
}

if (blk->prev && blk->prev->free) {
    heap_block_t *prv = blk->prev;
    prv->size += hdr_sz + blk->size;
    prv->next = blk->next;
    if (prv->next) {
        prv->next->prev = prv;
    }
}
}

void memory_init(void) {
size_t hdr_sz = block_hdr_aligned_size();
heap_head = (heap_block_t *)&heap_pool[0];
heap_head->size = (HEAP_SIZE > hdr_sz) ? (HEAP_SIZE - hdr_sz) : 0U;
heap_head->free = 1;
heap_head->next = NULL;
heap_head->prev = NULL;

vga_writestring("[MEM] 64-bit identity paging & coalescing heap initialized (16KB pool).\n");
}

void* kmalloc(unsigned int size) {
if (size == 0U || !heap_head) return NULL;

size_t req = align_up((size_t)size, HEAP_ALIGN);
size_t hdr_sz = block_hdr_aligned_size();
heap_block_t *curr = heap_head;

while (curr) {
    if (curr->free && curr->size >= req) {
        if (curr->size >= req + hdr_sz + MIN_SPLIT_SIZE) {
            uint8_t *split_addr = (uint8_t *)curr + hdr_sz + req;
            heap_block_t *rem = (heap_block_t *)split_addr;
            rem->size = curr->size - req - hdr_sz;
            rem->free = 1;
            rem->next = curr->next;
            rem->prev = curr;
            if (rem->next) {
                rem->next->prev = rem;
            }
            curr->next = rem;
            curr->size = req;
        }
        curr->free = 0;
        return (void *)((uint8_t *)curr + hdr_sz);
    }
    curr = curr->next;
}

return NULL;
}

void kfree(void* ptr) {
if (!ptr || !heap_head) return;

size_t hdr_sz = block_hdr_aligned_size();
uint8_t *heap_start = &heap_pool[0];
uint8_t *heap_end = &heap_pool[HEAP_SIZE];
uint8_t *raw = (uint8_t *)ptr;

if (raw < heap_start + hdr_sz || raw >= heap_end) {
    return;
}

heap_block_t *blk = (heap_block_t *)(raw - hdr_sz);
if (blk->free) {
    return;
}

blk->free = 1;
coalesce_around(blk);
}

unsigned int memory_total_bytes(void) {
    return (unsigned int)HEAP_SIZE;
}

unsigned int memory_free_bytes(void) {
    if (!heap_head) return 0U;
    size_t free_sum = 0U;
    heap_block_t *curr = heap_head;
    while (curr) {
        if (curr->free) free_sum += curr->size;
        curr = curr->next;
    }
    return (unsigned int)free_sum;
}

unsigned int memory_used_bytes(void) {
    unsigned int tot = memory_total_bytes();
    unsigned int fr = memory_free_bytes();
    return (tot >= fr) ? (tot - fr) : 0U;
}
