#include <stdint.h>
#include <stddef.h>
#include "../../include/vbe.h"

static volatile uint32_t *g_lfb = (volatile uint32_t *)0xE0000000;
static int g_dirty = 0;
static int g_dx0 = 0, g_dy0 = 0, g_dx1 = 0, g_dy1 = 0;

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void vbe_set_lfb_target(uintptr_t addr) {
    if (addr != 0 && addr != 0xFFFFFFFFU) {
        g_lfb = (volatile uint32_t *)addr;
    }
}

void vbe_mark_dirty(int x, int y, int w, int h) {
    int x0 = clamp_i(x, 0, 1920);
    int y0 = clamp_i(y, 0, 1080);
    int x1 = clamp_i(x + w, 0, 1920);
    int y1 = clamp_i(y + h, 0, 1080);
    if (x0 >= x1 || y0 >= y1) return;

    if (!g_dirty) {
        g_dx0 = x0; g_dy0 = y0;
        g_dx1 = x1; g_dy1 = y1;
        g_dirty = 1;
    } else {
        if (x0 < g_dx0) g_dx0 = x0;
        if (y0 < g_dy0) g_dy0 = y0;
        if (x1 > g_dx1) g_dx1 = x1;
        if (y1 > g_dy1) g_dy1 = y1;
    }
}

void vbe_clear_dirty(void) {
    g_dirty = 0;
    g_dx0 = g_dy0 = g_dx1 = g_dy1 = 0;
}

void vbe_present_dirty(void) {
    if (!g_dirty || !g_lfb) return;
    uint32_t *back = vbe_get_framebuffer();
    uint32_t pitch = vbe_get_pitch();
    if (!back || pitch == 0) return;

    int copy_w = g_dx1 - g_dx0;
    for (int row = g_dy0; row < g_dy1; row++) {
        size_t off = (size_t)row * (size_t)pitch + (size_t)g_dx0;
        uint32_t *src = back + off;
        volatile uint32_t *dst = g_lfb + off;
        for (int col = 0; col < copy_w; col++) {
            dst[col] = src[col];
        }
    }
    vbe_clear_dirty();
}
