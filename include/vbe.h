#ifndef VBE_H
#define VBE_H

#include <stdint.h>
#include <stddef.h>

void *memcpy(void *dest, const void *src, size_t n);

void vbe_init(void);
void vbe_set_framebuffer(unsigned int addr);
uint32_t *vbe_get_framebuffer(void);
void vbe_set_pitch(uint32_t pitch);
uint32_t vbe_get_pitch(void);
void vbe_swap_buffers(void);

uint32_t vbe_blend_pixel(uint32_t fg, uint32_t bg, uint8_t alpha);
int vbe_draw_smooth_text(int cx, int cy, char c, int scale, uint32_t fg, uint32_t *fb, uint32_t pitch, int clip_x1, int clip_y1, int clip_x2, int clip_y2);
int vbe_draw_smooth_string(int cx, int cy, const char *str, int scale, uint32_t fg, uint32_t *fb, uint32_t pitch, int clip_x1, int clip_y1, int clip_x2, int clip_y2);
int vbe_measure_smooth_string(const char *str, int scale);
int vbe_draw_term_text(int cx, int cy, char c, uint32_t fg, uint32_t *fb, uint32_t pitch, int clip_x1, int clip_y1, int clip_x2, int clip_y2);

void vbe_set_lfb_target(uintptr_t addr);
void vbe_mark_dirty(int x, int y, int w, int h);
void vbe_clear_dirty(void);
void vbe_present_dirty(void);

#endif
