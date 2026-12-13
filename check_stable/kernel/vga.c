/* kernel/vga.c - VGA Text Mode Driver */
#include "../include/vga.h"

static volatile unsigned short* const VGA_MEMORY = (unsigned short*) 0xB8000;
static const int VGA_WIDTH = 80;
static const int VGA_HEIGHT = 25;
static int term_row = 0;
static int term_col = 0;

void vga_init(void) {
    vga_clear();
}

void vga_clear(void) {
    for (int y = 0; y < VGA_HEIGHT; y++) {
        for (int x = 0; x < VGA_WIDTH; x++) {
            VGA_MEMORY[y * VGA_WIDTH + x] = (0x0F << 8) | ' ';
        }
    }
    term_row = 0;
    term_col = 0;
}

void vga_putchar(char c) {
    if (c == '\n') {
        term_row++;
        term_col = 0;
        if (term_row >= VGA_HEIGHT) {
            vga_clear();
        }
        return;
    }
    if (c == '\b') {
        if (term_col > 0) {
            term_col--;
            VGA_MEMORY[term_row * VGA_WIDTH + term_col] = (0x0F << 8) | ' ';
        }
        return;
    }
    VGA_MEMORY[term_row * VGA_WIDTH + term_col] = (0x0F << 8) | c;
    term_col++;
    if (term_col >= VGA_WIDTH) {
        term_col = 0;
        term_row++;
    }
}

void vga_writestring(const char* str) {
    for (int i = 0; str[i] != '\0'; i++) {
        vga_putchar(str[i]);
    }
}
