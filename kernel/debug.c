#include <stdint.h>

#define COM1 0x3F8

static inline void outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

void serial_init(void) {
    outb(COM1 + 1, 0x00);    // Disable interrupts
    outb(COM1 + 3, 0x80);    // Enable DLAB (set baud rate divisor)
    outb(COM1 + 0, 0x03);    // Set divisor to 3 (38400 baud)
    outb(COM1 + 1, 0x00);    // High byte
    outb(COM1 + 3, 0x03);    // 8 bits, no parity, one stop bit
    outb(COM1 + 2, 0xC7);    // Enable FIFO, clear with 14-byte threshold
    outb(COM1 + 4, 0x0B);    // Enable IRQs, RTS/DSR set
}

void serial_print(const char *str) {
    for (int i = 0; str[i] != '\0'; i++) {
        // Wait until transmit holding register is empty
        while ((inb(COM1 + 5) & 0x20) == 0);
        outb(COM1, str[i]);
    }
}
