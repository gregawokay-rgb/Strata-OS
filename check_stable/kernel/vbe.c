/* kernel/vbe.c - VBE with Pixel Reading Support */
#include "../include/vbe.h"

#define VBE_DISPI_IOPORT_INDEX 0x01CE
#define VBE_DISPI_IOPORT_DATA  0x01CF

#define VBE_DISPI_INDEX_XRES   1
#define VBE_DISPI_INDEX_YRES   2
#define VBE_DISPI_INDEX_BPP    3
#define VBE_DISPI_INDEX_ENABLE 4

#define VBE_DISPI_DISABLED     0
#define VBE_DISPI_ENABLED      1
#define VBE_DISPI_LFB_ENABLED  0x40

#define WIDTH 1024
#define HEIGHT 768

static volatile uintptr_t * fb = (volatile uintptr_t *) 0xE0000000;

static inline void outw(unsigned short port, unsigned short val) {
    __asm__ volatile("outw %0, %1" : : "a"(val), "Nd"(port));
}

static inline void outl(unsigned short port, unsigned int val) {
    __asm__ volatile("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned int inl(unsigned short port) {
    unsigned int ret;
    __asm__ volatile("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static void vbe_write(unsigned short index, unsigned short val) {
    outw(VBE_DISPI_IOPORT_INDEX, index);
    outw(VBE_DISPI_IOPORT_DATA, val);
}

static unsigned int pci_config_read(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset) {
    unsigned int address = (1U << 31) | (bus << 16) | (slot << 11) | (func << 8) | (offset & 0xFC);
    outl(0xCF8, address);
    return inl(0xCFC);
}

static unsigned int find_vbe_framebuffer(void) {
    for (unsigned char slot = 0; slot < 32; slot++) {
        unsigned int vendor_device = pci_config_read(0, slot, 0, 0x00);
        if ((vendor_device & 0xFFFF) == 0x1234 && ((vendor_device >> 16) & 0xFFFF) == 0x1111) {
            unsigned int bar0 = pci_config_read(0, slot, 0, 0x10);
            unsigned int fb_addr = bar0 & 0xFFFFFFF0;
            if (fb_addr != 0) return fb_addr;
        }
    }
    return 0;
}

void vbe_init_with_addr(unsigned int fb_address) {
    vbe_write(VBE_DISPI_INDEX_ENABLE, VBE_DISPI_DISABLED);
    vbe_write(VBE_DISPI_INDEX_XRES, WIDTH);
    vbe_write(VBE_DISPI_INDEX_YRES, HEIGHT);
    vbe_write(VBE_DISPI_INDEX_BPP, 32);
    vbe_write(VBE_DISPI_INDEX_ENABLE, VBE_DISPI_ENABLED | VBE_DISPI_LFB_ENABLED);

    unsigned int detected_fb = find_vbe_framebuffer();
    if (detected_fb != 0) {
        fb = (volatile uintptr_t *) detected_fb;
    } else if (fb_address != 0) {
        fb = (volatile uintptr_t *) fb_address;
    } else {
        fb = (volatile uintptr_t *) 0xE0000000;
    }
}

void vbe_putpixel(int x, int y, unsigned int color) {
    if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT) {
        fb[y * WIDTH + x] = color;
    }
}

unsigned int vbe_getpixel(int x, int y) {
    if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT) {
        return fb[y * WIDTH + x];
    }
    return 0;
}
