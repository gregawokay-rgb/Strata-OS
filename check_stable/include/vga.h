#ifndef VGA_H
#define VGA_H

void vga_init(void);
void vga_putchar(char c);
void vga_writestring(const char* str);
void vga_clear(void);

#endif
