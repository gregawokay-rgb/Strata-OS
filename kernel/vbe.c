#include <stdint.h>
#include <stddef.h>

void *memcpy(void *dest, const void *src, size_t n) {
    char *d = (char *)dest;
    const char *s = (const char *)src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dest;
}

// Explicit 64-bit pointer pointing to the PCI framebuffer base
static volatile uint32_t *hardware_fb = (volatile uint32_t *)0xE0000000;

// Off-screen back-buffer scaled to 1920x1080 Full HD
static uint32_t back_buffer[1920 * 1080];

void vbe_init(void) {
    for (int i = 0; i < 1920 * 1080; i++) {
        back_buffer[i] = 0;
    }
}

void vbe_set_framebuffer(unsigned int addr) {
    if (addr != 0 && addr != 0xFFFFFFFF) {
        hardware_fb = (volatile uint32_t *)(uintptr_t)addr;
    }
}

uint32_t *vbe_get_framebuffer(void) {
    // Return the safe RAM back-buffer for all drawing operations
    return (uint32_t *)back_buffer;
}

void vbe_set_pitch(uint32_t pitch) {
    (void)pitch;
}

uint32_t vbe_get_pitch(void) {
    return 1920; // Enforce exact 1920 pixel scanline pitch
}

void vbe_swap_buffers(void) {
    // Flush the fully composed back-buffer to hardware VBE framebuffer in one seamless frame
    for (int i = 0; i < 1920 * 1080; i++) {
        hardware_fb[i] = back_buffer[i];
    }
}
