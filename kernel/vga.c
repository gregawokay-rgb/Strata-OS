#include <stdint.h>

static volatile unsigned short *vga_buffer = (volatile unsigned short *)0xB8000;
static int vga_enabled = 0;

void vga_init(void) {
    vga_enabled = 0;
}

void vga_print_char(char c) {
    if (!vga_enabled) {
        unsigned short port = 0x3F8;
        __asm__ __volatile__("outb %0, %1" : : "a"((unsigned char)c), "Nd"(port));
        return;
    }

    if (c != '\n') {
        vga_buffer[0] = (unsigned short)c | (0x0F << 8);
    }
}

void vga_writestring(const char* str) {
    if (!str) return;
    for (int i = 0; str[i] != '\0'; i++) {
        vga_print_char(str[i]);
    }
}
