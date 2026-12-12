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

    for (int y = -6; y <= wh + 8; y++) {
        int py = wy + y;
        if (py < 0 || py >= 1080) continue;
        for (int x = -6; x <= ww + 8; x++) {
            int px = wx + x;
            if (px < 0 || px >= 1920) continue;

            uint8_t inside = rounded_rect_coverage(x, y, ww, wh, radius);
            if (inside == 255) continue;

            int dx = 0;
            if (x < 0) dx = -x;
            else if (x >= ww) dx = x - ww + 1;

            int dy = 0;
            if (y < 0) dy = -y;
            else if (y >= wh) dy = y - wh + 1;

            int dist = dx > dy ? dx : dy;
            if (dist > 0 && dist <= 8) {
                uint32_t *dest = fb + (py * pitch + px);
                int num = (9 - dist) * (9 - dist) * 120;
                uint8_t shadow_alpha = (uint8_t)(num / 81);
                uint8_t inv_inside = (uint8_t)(255U - inside);
                uint8_t eff_alpha = (uint8_t)(((uint32_t)shadow_alpha * inv_inside) / 255U);
                if (eff_alpha > 0) {
                    *dest = vbe_blend_pixel(0x020617, *dest, eff_alpha);
                }
            }
        }
    }

    for (int y = -1; y <= wh; y++) {
        int py = wy + y;
        if (py < 0 || py >= 1080) continue;

        for (int x = -1; x <= ww; x++) {
            int px = wx + x;
            if (px < 0 || px >= 1920) continue;

            uint8_t cov = rounded_rect_coverage(x, y, ww, wh, radius);
            if (cov == 0) continue;

            uint32_t color = 0x1E293B;
            uint8_t edge_alpha = cov;

            uint8_t inner_cov = rounded_rect_coverage(x - 1, y - 1, ww - 2, wh - 2, radius > 1 ? radius - 1 : 0);
            if (y < 32) {
                color = win->active ? 0x0F172A : 0x1E293B;
                if (y == 31) {
                    color = win->active ? 0x1D4ED8 : 0x273549;
                }
            } else if (inner_cov < 255) {
                color = win->active ? 0x38BDF8 : 0x334155;
            }

            uint32_t *dst = &fb[py * pitch + px];
            uint32_t base_blended = (edge_alpha == 255) ? (0xFF000000U | color) : vbe_blend_pixel(color, *dst, edge_alpha);

            uint32_t btn_col = 0;
            uint8_t btn_alpha = 0;
            if (control_button_at(x, y, ww, &btn_col, &btn_alpha)) {
                uint8_t final_a = (uint8_t)(((uint32_t)btn_alpha * edge_alpha) / 255U);
                *dst = vbe_blend_pixel(btn_col, base_blended, final_a);
            } else {
                *dst = base_blended;
            }
        }
    }

    int tx = wx + 14;
    int ty = wy + 9;
    int clip_r = wx + ww - 68;
    for (int i = 0; win->title[i] != '\0'; i++) {
        if (tx >= clip_r) break;
        tx += vbe_draw_term_text(tx, ty, win->title[i], 0xF8FAFC, fb, pitch, wx + 4, wy + 2, clip_r, wy + 30);
    }
}
