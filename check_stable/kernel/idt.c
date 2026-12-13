/* kernel/idt.c - Basic Interrupt Descriptor Table */
#include "../include/idt.h"

// IDT entry structure
typedef struct {
    unsigned short base_low;
    unsigned short sel;
    unsigned char zero;
    unsigned char flags;
    unsigned short base_high;
} __attribute__((packed)) idt_entry_t;

// IDT pointer structure
typedef struct {
    unsigned short limit;
    unsigned int base;
} __attribute__((packed)) idt_ptr_t;

#define IDT_ENTRIES 256
static idt_entry_t idt[IDT_ENTRIES];
static idt_ptr_t idt_ptr;

// Assembly function to load the IDT
extern void idt_flush(unsigned int);

void idt_set_gate(int n, unsigned int handler, unsigned short sel, unsigned char flags) {
    idt[n].base_low = handler & 0xFFFF;
    idt[n].sel = sel;
    idt[n].zero = 0;
    idt[n].flags = flags;
    idt[n].base_high = (handler >> 16) & 0xFFFF;
}

// Default generic exception handler
void exception_handler(void) {
    volatile char* video = (volatile char*) 0xB8000;
    const char* msg = "CPU EXCEPTION TRAPPED!";
    for (int i = 0; msg[i] != '\0'; i++) {
        video[i * 2]     = msg[i];
        video[i * 2 + 1] = 0x4F; // White text on red background
    }
    while (1) { __asm__("hlt"); }
}

void idt_init(void) {
    idt_ptr.limit = sizeof(idt_entry_t) * IDT_ENTRIES - 1;
    idt_ptr.base = (unsigned int)&idt;

    // Clear IDT
    __builtin_memset(&idt, 0, sizeof(idt_entry_t) * IDT_ENTRIES);

    // Load IDT pointer using inline assembly
    __asm__ volatile("lidt (%0)" : : "r" (&idt_ptr));
}
