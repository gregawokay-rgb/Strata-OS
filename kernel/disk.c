#include "../include/io.h"

static inline unsigned short inw(unsigned short port) {
    unsigned short result;
    __asm__ __volatile__("inw %1, %0" : "=a" (result) : "Nd" (port));
    return result;
}

static inline void outw(unsigned short port, unsigned short val) {
    __asm__ __volatile__("outw %0, %1" : : "a" (val), "Nd" (port));
}

void disk_read_sector(unsigned int lba, unsigned char *buffer) {
    while (inb(0x1F7) & 0x80);

    outb(0x1F6, 0xE0 | ((lba >> 24) & 0x0F));
    outb(0x1F2, 1);
    outb(0x1F3, (unsigned char)(lba & 0xFF));
    outb(0x1F4, (unsigned char)((lba >> 8) & 0xFF));
    outb(0x1F5, (unsigned char)((lba >> 16) & 0xFF));
    outb(0x1F7, 0x20);

    while (1) {
        unsigned char status = inb(0x1F7);
        if ((status & 0x80) == 0 && (status & 0x08) != 0) break;
        if (status & 0x01) break;
    }

    unsigned short *p = (unsigned short *)buffer;
    for (int i = 0; i < 256; i++) {
        p[i] = inw(0x1F0);
    }
}

void disk_read_sectors(unsigned int start_lba, unsigned char *buffer, int sector_count) {
    for (int i = 0; i < sector_count; i++) {
        disk_read_sector(start_lba + i, buffer + (i * 512));
    }
}

void disk_write_sector(unsigned int lba, const unsigned char *buffer) {
    while (inb(0x1F7) & 0x80);

    outb(0x1F6, 0xE0 | ((lba >> 24) & 0x0F));
    outb(0x1F2, 1);
    outb(0x1F3, (unsigned char)(lba & 0xFF));
    outb(0x1F4, (unsigned char)((lba >> 8) & 0xFF));
    outb(0x1F5, (unsigned char)((lba >> 16) & 0xFF));
    outb(0x1F7, 0x30);

    while (1) {
        unsigned char status = inb(0x1F7);
        if ((status & 0x80) == 0 && (status & 0x08) != 0) break;
        if (status & 0x01) break;
    }

    const unsigned short *p = (const unsigned short *)buffer;
    for (int i = 0; i < 256; i++) {
        outw(0x1F0, p[i]);
    }

    outb(0x1F7, 0xE7);
    while (inb(0x1F7) & 0x80);
}
