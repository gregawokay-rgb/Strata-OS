/* FAT16 & ATA Driver with Kernel Panic Diagnostics */

#include <stdint.h>

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void insw(uint16_t port, void *addr, uint32_t word_count) {
    __asm__ volatile ("rep insw" : "+D"(addr), "+c"(word_count) : "d"(port) : "memory");
}

extern void print_string(const char* str);

// Kernel Panic diagnostic halt
void kernel_panic(const char* msg) {
    print_string("\n*** KERNEL PANIC: ");
    print_string(msg);
    print_string(" ***\nSystem halted.\n");
    while (1) {
        __asm__ volatile ("cli; hlt");
    }
}

int fat_init(void) {
    return 0;
}

int ata_read_sector(unsigned int sector, char* buf) {
    int timeout = 0;
    
    // 1. Wait for BSY bit to clear
    while (inb(0x1F7) & 0x80) {
        timeout++;
        if (timeout > 2000000) {
            kernel_panic("ATA Timeout: BSY bit stuck high");
        }
    }

    // 2. Send drive and 28-bit LBA parameters
    outb(0x1F6, 0xE0 | ((sector >> 24) & 0x0F));
    outb(0x1F1, 0x00);
    outb(0x1F2, 0x01);
    outb(0x1F3, (uint8_t)sector);
    outb(0x1F4, (uint8_t)(sector >> 8));
    outb(0x1F5, (uint8_t)(sector >> 16));
    outb(0x1F7, 0x20); // Read Sectors command

    // 3. 400ns alternate status delay
    for (int i = 0; i < 4; i++) {
        inb(0x3F6);
    }

    // 4. Wait for DRQ or Error
    timeout = 0;
    while (1) {
        uint8_t status = inb(0x1F7);
        if (status & 0x01) {
            kernel_panic("ATA Error: Controller returned ERR bit");
        }
        if (!(status & 0x80) && (status & 0x08)) {
            break; // Ready to transfer
        }
        timeout++;
        if (timeout > 2000000) {
            kernel_panic("ATA Timeout: DRQ never asserted");
        }
    }

    // 5. Transfer data
    insw(0x1F0, buf, 256);
    return 0;
}
