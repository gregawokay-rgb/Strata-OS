#include <stddef.h>
#include <stdint.h>

static inline uint32_t div255_fast(uint32_t v) {
    return (v + 1U + (v >> 8)) >> 8;
}

uint32_t alpha_blend(uint32_t fg, uint32_t bg, uint8_t alpha) {
    if (alpha == 255) return fg;
    if (alpha == 0) return bg;

    uint32_t a = (uint32_t)alpha;
    uint32_t inv_alpha = 255U - a;

    uint32_t fg_r = (fg >> 16) & 0xFFU;
    uint32_t fg_g = (fg >> 8) & 0xFFU;
    uint32_t fg_b = fg & 0xFFU;

    uint32_t bg_r = (bg >> 16) & 0xFFU;
    uint32_t bg_g = (bg >> 8) & 0xFFU;
    uint32_t bg_b = bg & 0xFFU;

    uint32_t r = div255_fast(fg_r * a + bg_r * inv_alpha);
    uint32_t g = div255_fast(fg_g * a + bg_g * inv_alpha);
    uint32_t b = div255_fast(fg_b * a + bg_b * inv_alpha);

    return (r << 16) | (g << 8) | b;
}

void compositor_draw_window_frame(uint32_t *fb, int screen_width, int win_x, int win_y, int win_w, int win_h) {
    if (!fb || screen_width <= 0 || win_w <= 0 || win_h <= 0) return;
    const uint32_t trim_a = 155U;
    const uint32_t trim_inv = 255U - trim_a;
    const uint32_t trim_r_fg = 0x38U * trim_a;
    const uint32_t trim_g_fg = 0xBDU * trim_a;
    const uint32_t trim_b_fg = 0xF8U * trim_a;

    const uint32_t glass_a = 188U;
    const uint32_t glass_inv = 255U - glass_a;
    const uint32_t glass_r_fg = 0x0FU * glass_a;
    const uint32_t glass_g_fg = 0x17U * glass_a;
    const uint32_t glass_b_fg = 0x2AU * glass_a;

    int x_start = (win_x < 0) ? 0 : win_x;
    int x_end = (win_x + win_w > screen_width) ? screen_width : (win_x + win_w);
    if (x_start >= x_end) return;

    int y_start = (win_y < 0) ? 0 : win_y;
    int y_end = (win_y + win_h > 1080) ? 1080 : (win_y + win_h);
    if (y_start >= y_end) return;

    for (int py = y_start; py < y_end; py++) {
        int y = py - win_y;
        uint32_t *row_dest = fb + ((size_t)py * (size_t)screen_width);
        int is_horiz_border = (y == 0 || y == win_h - 1);

        for (int px = x_start; px < x_end; px++) {
            int x = px - win_x;
            if (y < 4 && (x < 4 || x >= win_w - 4)) {
                continue;
            }
            uint32_t bg = row_dest[px];
            if (is_horiz_border || x == 0 || x == win_w - 1) {
                uint32_t r = div255_fast(trim_r_fg + ((bg >> 16) & 0xFFU) * trim_inv);
                uint32_t g = div255_fast(trim_g_fg + ((bg >> 8) & 0xFFU) * trim_inv);
                uint32_t b = div255_fast(trim_b_fg + (bg & 0xFFU) * trim_inv);
                row_dest[px] = (r << 16) | (g << 8) | b;
            } else {
                uint32_t r = div255_fast(glass_r_fg + ((bg >> 16) & 0xFFU) * glass_inv);
                uint32_t g = div255_fast(glass_g_fg + ((bg >> 8) & 0xFFU) * glass_inv);
                uint32_t b = div255_fast(glass_b_fg + (bg & 0xFFU) * glass_inv);
                row_dest[px] = (r << 16) | (g << 8) | b;
            }
        }
    }
}
