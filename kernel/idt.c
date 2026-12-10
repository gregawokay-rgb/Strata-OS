#include <stdint.h>
#include "../include/terminal.h"

struct idt_entry {
    unsigned short offset_1;
    unsigned short selector;
    unsigned char ist;
    unsigned char type_attr;
    unsigned short offset_2;
    unsigned int offset_3;
    unsigned int zero;
} __attribute__((packed));

struct idt_ptr {
    unsigned short limit;
    unsigned long long base;
} __attribute__((packed));

extern void keyboard_handler_asm(void);
extern void mouse_handler_asm(void);

static struct idt_entry idt[256];
static struct idt_ptr idtp;

static inline void serial_write_str(const char *s) {
    while (*s) {
        __asm__ __volatile__("outb %0, %1" : : "a"((uint8_t)*s), "Nd"((uint16_t)0x3F8));
        s++;
    }
}

void idt_set_gate(unsigned char num, unsigned long base, unsigned short sel, unsigned char flags) {
    idt[num].offset_1 = (base & 0xFFFF);
    idt[num].selector = sel;
    idt[num].ist = 0;
    idt[num].type_attr = flags;
    idt[num].offset_2 = (base >> 16) & 0xFFFF;
    idt[num].offset_3 = (base >> 32) & 0xFFFFFFFF;
    idt[num].zero = 0;
}

void cpu_exception_handler(void) {
    uint64_t cr2_val = 0;
    __asm__ __volatile__("mov %%cr2, %0" : "=r"(cr2_val));
    (void)cr2_val;

    serial_write_str("\n[PANIC] Unhandled CPU exception! Halting.\n");
    terminal_print("\n[PANIC] Unhandled CPU exception! Halting.\n");

    while (1) {
        __asm__ __volatile__("cli; hlt");
    }
}

void default_interrupt_handler(void) {
    __asm__ __volatile__(
        "outb %0, %1\n\t"
        : : "a"((unsigned char)0x20), "Nd"((unsigned short)0x20)
    );
}

void idt_init(void) {
    idtp.limit = (sizeof(struct idt_entry) * 256) - 1;
    idtp.base = (unsigned long long)&idt;

    for (int i = 0; i < 256; i++) {
        idt_set_gate(i, (unsigned long)cpu_exception_handler, 0x08, 0x8E);
    }

    for (int i = 32; i < 48; i++) {
        idt_set_gate(i, (unsigned long)default_interrupt_handler, 0x08, 0x8E);
    }

    idt_set_gate(33, (unsigned long)keyboard_handler_asm, 0x08, 0x8E);
    idt_set_gate(44, (unsigned long)mouse_handler_asm, 0x08, 0x8E);

    __asm__ __volatile__("lidt %0" : : "m"(idtp));
}
