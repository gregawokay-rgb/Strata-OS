#include <stdint.h>
#include "../include/terminal.h"

#define PCI_CONFIG_ADDR 0xCF8
#define PCI_CONFIG_DATA 0xCFC

static inline void outl(unsigned short port, unsigned int val) {
    __asm__ __volatile__("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned int inl(unsigned short port) {
    unsigned int ret;
    __asm__ __volatile__("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

unsigned int pci_read_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset) {
    unsigned int addr = (1U << 31) |
                        ((unsigned int)bus << 16) |
                        ((unsigned int)(slot & 0x1F) << 11) |
                        ((unsigned int)(func & 0x07) << 8) |
                        ((unsigned int)offset & 0xFC);
    outl(PCI_CONFIG_ADDR, addr);
    return inl(PCI_CONFIG_DATA);
}

void pci_write_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset, unsigned int value) {
    unsigned int addr = (1U << 31) |
                        ((unsigned int)bus << 16) |
                        ((unsigned int)(slot & 0x1F) << 11) |
                        ((unsigned int)(func & 0x07) << 8) |
                        ((unsigned int)offset & 0xFC);
    outl(PCI_CONFIG_ADDR, addr);
    outl(PCI_CONFIG_DATA, value);
}

void pci_init(void) {
    int dev_count = 0;
    for (unsigned int bus = 0; bus < 32; bus++) {
        for (unsigned int slot = 0; slot < 32; slot++) {
            unsigned int id = pci_read_config((unsigned char)bus, (unsigned char)slot, 0, 0);
            unsigned short vendor = (unsigned short)(id & 0xFFFF);
            if (vendor != 0xFFFF && vendor != 0x0000) {
                dev_count++;
            }
        }
    }
    (void)dev_count;
    terminal_print("[PCI] Bus scan complete.\n");
}
