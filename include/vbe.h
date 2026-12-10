#ifndef VBE_H
#define VBE_H

#include <stdint.h>

void vbe_init(void);
void vbe_set_framebuffer(unsigned int addr);
uint32_t *vbe_get_framebuffer(void);
void vbe_set_pitch(uint32_t pitch);
uint32_t vbe_get_pitch(void);
void vbe_swap_buffers(void);

#endif
