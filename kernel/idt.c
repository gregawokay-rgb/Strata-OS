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

static void write_hex64_backend(uint64_t val, int to_terminal) {
    static const char hex[] = "0123456789ABCDEF";
    char buf[19];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++) {
        buf[2 + i] = hex[(val >> ((15 - i) * 4)) & 0xFU];
    }
    buf[18] = '\0';

    if (to_terminal) {
        terminal_print(buf);
    } else {
        serial_write_str(buf);
    }
}

static void panic_emit_str(const char *s) {
    serial_write_str(s);
    terminal_print(s);
}

static void panic_emit_hex64(uint64_t val) {
    write_hex64_backend(val, 0);
    write_hex64_backend(val, 1);
}

void cpu_exception_handler(void) {
    uint64_t cr2_val = 0;
    uint64_t rip_val = 0;
    uint64_t cs_val = 0;
    uint64_t rsp_val = 0;
    uint64_t *frame = (uint64_t *)__builtin_frame_address(0);

    __asm__ __volatile__("mov %%cr2, %0" : "=r"(cr2_val));

    /* Frame pointer points to saved RBP; [frame + 1] is return RIP */
    if (frame) {
        rip_val = frame[1];
        cs_val = frame[2];
        rsp_val = frame[4];
    }

    panic_emit_str("\n[PANIC] Unhandled CPU exception!\n  RIP=");
    panic_emit_hex64(rip_val);
    panic_emit_str(" CS=");
    panic_emit_hex64(cs_val);
    panic_emit_str("\n  RSP=");
    panic_emit_hex64(rsp_val);
    panic_emit_str(" CR2=");
    panic_emit_hex64(cr2_val);
    panic_emit_str("\nHalting.\n");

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
