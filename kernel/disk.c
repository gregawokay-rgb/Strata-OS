#include "../include/io.h"

static inline unsigned short inw(unsigned short port) {
    unsigned short result;
    __asm__ __volatile__("inw %1, %0" : "=a" (result) : "Nd" (port));
    return result;
}

static inline void outw(unsigned short port, unsigned short val) {
    __asm__ __volatile__("outw %0, %1" : : "a" (val), "Nd" (port));
}

static void disk_zero_sector(unsigned char *buffer) {
    for (int i = 0; i < 512; i++) {
        buffer[i] = 0;
    }
}

static int ata_pio_unavailable = 0;

void disk_read_sector(unsigned int lba, unsigned char *buffer) {
    if (!buffer) return;
    if (ata_pio_unavailable) {
        disk_zero_sector(buffer);
        return;
    }

    unsigned int spin = 0;
    while ((inb(0x1F7) & 0x80) != 0) {
        if (++spin > 1000000U) {
            ata_pio_unavailable = 1;
            disk_zero_sector(buffer);
            return;
        }
    }

    outb(0x1F6, 0xE0 | ((lba >> 24) & 0x0F));
    outb(0x1F2, 1);
    outb(0x1F3, (unsigned char)(lba & 0xFF));
    outb(0x1F4, (unsigned char)((lba >> 8) & 0xFF));
    outb(0x1F5, (unsigned char)((lba >> 16) & 0xFF));
    outb(0x1F7, 0x20);

    spin = 0;
    while (1) {
        unsigned char status = inb(0x1F7);
        if (status == 0xFFU) {
            ata_pio_unavailable = 1;
            disk_zero_sector(buffer);
            return;
        }
        if ((status & 0x01U) != 0) {
            disk_zero_sector(buffer);
            return;
        }
        if ((status & 0x80U) == 0 && (status & 0x08U) != 0) break;
        if (++spin > 1000000U) {
            ata_pio_unavailable = 1;
            disk_zero_sector(buffer);
            return;
        }
    }

    unsigned short *p = (unsigned short *)buffer;
    for (int i = 0; i < 256; i++) {
        p[i] = inw(0x1F0);
    }
}

void disk_read_sectors(unsigned int start_lba, unsigned char *buffer, int sector_count) {
    if (!buffer || sector_count <= 0) return;

    for (int i = 0; i < sector_count; i++) {
        disk_read_sector(start_lba + (unsigned int)i, buffer + (i * 512));
    }
}

void disk_write_sector(unsigned int lba, const unsigned char *buffer) {
    if (!buffer || ata_pio_unavailable) return;

    unsigned int spin = 0;
    while ((inb(0x1F7) & 0x80U) != 0) {
        if (++spin > 1000000U) {
            ata_pio_unavailable = 1;
            return;
        }
    }

    outb(0x1F6, 0xE0 | ((lba >> 24) & 0x0F));
    outb(0x1F2, 1);
    outb(0x1F3, (unsigned char)(lba & 0xFF));
    outb(0x1F4, (unsigned char)((lba >> 8) & 0xFF));
    outb(0x1F5, (unsigned char)((lba >> 16) & 0xFF));
    outb(0x1F7, 0x30);

    spin = 0;
    while (1) {
        unsigned char status = inb(0x1F7);
        if (status == 0xFFU) {
            ata_pio_unavailable = 1;
            return;
        }
        if ((status & 0x01U) != 0) return;
        if ((status & 0x80U) == 0 && (status & 0x08U) != 0) break;
        if (++spin > 1000000U) {
            ata_pio_unavailable = 1;
            return;
        }
    }

    const unsigned short *p = (const unsigned short *)buffer;
    for (int i = 0; i < 256; i++) {
        outw(0x1F0, p[i]);
    }

    outb(0x1F7, 0xE7);
    spin = 0;
    while ((inb(0x1F7) & 0x80U) != 0) {
        if (++spin > 1000000U) {
            ata_pio_unavailable = 1;
            return;
        }
    }
}
