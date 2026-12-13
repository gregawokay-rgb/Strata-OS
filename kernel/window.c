#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/strata_settings.h"
#include <stdint.h>

void window_create(Window *win, int x, int y, int width, int height, const char *title) {
    win->x = x;
    win->y = y;
    win->width = width;
    win->height = height;

    int i = 0;
    while (title && title[i] != '\0' && i < 31) {
        win->title[i] = title[i];
        i++;
    }
    win->title[i] = '\0';

    win->visible = 0;
    win->minimized = 0;
    win->maximized = 0;
    win->active = 0;
    win->prev_x = x;
    win->prev_y = y;
    win->prev_w = width;
    win->prev_h = height;
}

static int isqrt_u32(uint32_t v) {
    uint32_t res = 0;
    uint32_t bit = 1U << 30;
    while (bit > v) bit >>= 2;
    while (bit != 0) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return (int)res;
}

#define MAX_CORNER_R 32
static int lut_radius = -1;
static uint8_t corner_lut[MAX_CORNER_R + 1][MAX_CORNER_R + 1][MAX_CORNER_R + 1];

static void ensure_corner_lut(int radius) {
    if (radius < 1) radius = 1;
    if (radius > MAX_CORNER_R) radius = MAX_CORNER_R;
    if (lut_radius == radius) return;

    for (int dy = 0; dy <= radius; dy++) {
        for (int dx = 0; dx <= radius; dx++) {
            if (dx == 0 && dy == 0) {
                corner_lut[radius][dy][dx] = 255;
                continue;
            }
            int dist = isqrt_u32((uint32_t)(dx * dx + dy * dy));
            int delta16 = (dist - radius) * 16;
            if (delta16 <= -12) {
                corner_lut[radius][dy][dx] = 255;
            } else if (delta16 >= 12) {
                corner_lut[radius][dy][dx] = 0;
            } else {
                int cov = ((12 - delta16) * 255) / 24;
                if (cov < 0) cov = 0;
                if (cov > 255) cov = 255;
                corner_lut[radius][dy][dx] = (uint8_t)cov;
            }
        }
    }
    lut_radius = radius;
}

static uint8_t rounded_rect_coverage(int x, int y, int w, int h, int radius) {
    if (x < 0 || x >= w || y < 0 || y >= h) return 0;
    if (radius <= 0 || w <= 2 || h <= 2) return 255;

    int r = radius;
    if (r > MAX_CORNER_R) r = MAX_CORNER_R;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) return 255;

    int dx = 0;
    if (x < r) dx = r - x;
    else if (x >= w - r) dx = x - (w - 1 - r);

    int dy = 0;
    if (y < r) dy = r - y;
    else if (y >= h - r) dy = y - (h - 1 - r);

    if (dx == 0 || dy == 0) return 255;

    ensure_corner_lut(r);
    if (dx > r) dx = r;
    if (dy > r) dy = r;
    return corner_lut[r][dy][dx];
}

static int control_button_at(int x, int y, int ww, uint32_t *out_color, uint8_t *out_alpha) {
    if (y < 8 || y > 23) return 0;

    int bx0 = -1;
    uint32_t base_col = 0;

    if (x >= ww - 25 && x <= ww - 9) {
        bx0 = ww - 24;
        base_col = 0xFB7185; /* Close: soft rose */
    } else if (x >= ww - 43 && x <= ww - 27) {
        bx0 = ww - 42;
        base_col = 0xFBBF24; /* Maximize: warm amber */
    } else if (x >= ww - 61 && x <= ww - 45) {
        bx0 = ww - 60;
        base_col = 0x38BDF8; /* Minimize: sky blue */
    } else {
        return 0;
    }

    uint8_t cov = rounded_rect_coverage(x - bx0, y - 9, 15, 14, 6);
    if (cov == 0) return 0;

    *out_color = base_col;
    *out_alpha = cov;
    return 1;
}

void window_blit(Window *win) {
    if (!win) return;
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;

    uint32_t pitch = vbe_get_pitch();
    int wx = win->x;
    int wy = win->y;
    int ww = win->width;
    int wh = win->height;
    int radius = strata_settings.corner_radius > 0 ? strata_settings.corner_radius : 8;
    int inner_r = radius > 1 ? radius - 1 : 0;
    uint32_t border_col = win->active ? 0x38BDF8U : 0x334155U;
    uint32_t title_col = win->active ? 0x0F172AU : 0x1E293BU;
    uint32_t title_line_col = win->active ? 0x1D4ED8U : 0x273549U;

    int sy0 = wy - 8 < 0 ? 0 : wy - 8;
    int sy1 = wy + wh + 8 >= 1080 ? 1079 : wy + wh + 8;
    int sx0_min = wx - 8 < 0 ? 0 : wx - 8;
    int sx1_max = wx + ww + 8 >= 1920 ? 1919 : wx + ww + 8;

    for (int py = sy0; py <= sy1; py++) {
        int y = py - wy;
        int dy = (y < 0) ? -y : ((y >= wh) ? (y - wh + 1) : 0);
        if (dy > 8) continue;

        for (int px = sx0_min; px <= sx1_max; px++) {
            int x = px - wx;
            if (x >= 0 && x < ww && y >= 0 && y < wh) {
                if (ww > 0 && wx + ww - 1 > px) {
                    px = wx + ww - 1;
                    continue;
                }
            }
            int dx = (x < 0) ? -x : ((x >= ww) ? (x - ww + 1) : 0);
            int dist = dx > dy ? dx : dy;
            if (dist <= 0 || dist > 8) continue;

            uint8_t inside = rounded_rect_coverage(x, y, ww, wh, radius);
            if (inside == 255) continue;

            uint32_t *dest = fb + ((size_t)py * pitch + (size_t)px);
            int num = (9 - dist) * (9 - dist) * 120;
            uint8_t shadow_alpha = (uint8_t)(num / 81);
            uint8_t inv_inside = (uint8_t)(255U - inside);
            uint8_t eff_alpha = (uint8_t)(((uint32_t)shadow_alpha * inv_inside) / 255U);
            if (eff_alpha > 0) {
                *dest = vbe_blend_pixel(0x020617U, *dest, eff_alpha);
            }
        }
    }

    int fast_x0 = radius > 2 ? radius : 2;
    int fast_x1 = ww - radius - 2;
    int fast_y0 = radius > 32 ? radius : 32;
    int fast_y1 = wh - radius - 2;

    for (int y = -1; y <= wh; y++) {
        int py = wy + y;
        if (py < 0 || py >= 1080) continue;

        if (y >= fast_y0 && y <= fast_y1 && fast_x0 <= fast_x1) {
            int s0 = wx + fast_x0;
            int s1 = wx + fast_x1;
            if (s0 < 0) s0 = 0;
            if (s1 >= 1920) s1 = 1919;
            if (s0 <= s1) {
                uint32_t *row_dst = &fb[(size_t)py * pitch];
                int p = s0;
                if ((((uintptr_t)&row_dst[p]) & 7u) != 0 && p <= s1) {
                    row_dst[p++] = 0xFF1E293BU;
                }
                uint64_t *p64 = (uint64_t *)&row_dst[p];
                while (p + 1 <= s1) {
                    *p64++ = 0xFF1E293BFF1E293BULL;
                    p += 2;
                }
                while (p <= s1) {
                    row_dst[p++] = 0xFF1E293BU;
                }
            }

            for (int x = -1; x < fast_x0; x++) {
                int px = wx + x;
                if (px < 0 || px >= 1920) continue;
                uint8_t cov = rounded_rect_coverage(x, y, ww, wh, radius);
                if (cov == 0) continue;
                uint32_t color = (x == 0) ? border_col : 0x1E293BU;
                uint32_t *dst = &fb[(size_t)py * pitch + (size_t)px];
                *dst = (cov == 255) ? (0xFF000000U | color) : vbe_blend_pixel(color, *dst, cov);
            }

            for (int x = fast_x1 + 1; x <= ww; x++) {
                int px = wx + x;
                if (px < 0 || px >= 1920) continue;
                uint8_t cov = rounded_rect_coverage(x, y, ww, wh, radius);
                if (cov == 0) continue;
                uint32_t color = (x == ww - 1) ? border_col : 0x1E293BU;
                uint32_t *dst = &fb[(size_t)py * pitch + (size_t)px];
                *dst = (cov == 255) ? (0xFF000000U | color) : vbe_blend_pixel(color, *dst, cov);
            }
            continue;
        }

        for (int x = -1; x <= ww; x++) {
            int px = wx + x;
            if (px < 0 || px >= 1920) continue;

            uint8_t cov = rounded_rect_coverage(x, y, ww, wh, radius);
            if (cov == 0) continue;

            uint32_t color = 0x1E293BU;
            if (y < 32) {
                color = (y == 31) ? title_line_col : title_col;
            } else if (x <= 0 || x >= ww - 1 || y >= wh - 1) {
                color = border_col;
            } else if (x < radius || x >= ww - radius || y < radius || y >= wh - radius) {
                uint8_t inner_cov = rounded_rect_coverage(x - 1, y - 1, ww - 2, wh - 2, inner_r);
                if (inner_cov < 255) color = border_col;
            }

            uint32_t *dst = &fb[(size_t)py * pitch + (size_t)px];
            uint32_t base_blended = (cov == 255) ? (0xFF000000U | color) : vbe_blend_pixel(color, *dst, cov);

            uint32_t btn_col = 0;
            uint8_t btn_alpha = 0;
            if (control_button_at(x, y, ww, &btn_col, &btn_alpha)) {
                uint8_t final_a = (uint8_t)(((uint32_t)btn_alpha * cov) / 255U);
                *dst = vbe_blend_pixel(btn_col, base_blended, final_a);
            } else {
                *dst = base_blended;
            }
        }
    }
}
