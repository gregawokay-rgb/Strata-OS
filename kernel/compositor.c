#include <stdint.h>

uint32_t alpha_blend(uint32_t fg, uint32_t bg, uint8_t alpha) {
    if (alpha == 255) return fg;
    if (alpha == 0) return bg;

    uint32_t inv_alpha = 255 - alpha;

    uint32_t fg_r = (fg >> 16) & 0xFF;
    uint32_t fg_g = (fg >> 8) & 0xFF;
    uint32_t fg_b = fg & 0xFF;

    uint32_t bg_r = (bg >> 16) & 0xFF;
    uint32_t bg_g = (bg >> 8) & 0xFF;
    uint32_t bg_b = bg & 0xFF;

    uint32_t r = (fg_r * alpha + bg_r * inv_alpha) / 255;
    uint32_t g = (fg_g * alpha + bg_g * inv_alpha) / 255;
    uint32_t b = (fg_b * alpha + bg_b * inv_alpha) / 255;

    return (r << 16) | (g << 8) | b;
}

void compositor_draw_window_frame(uint32_t *fb, int screen_width, int win_x, int win_y, int win_w, int win_h) {
    uint32_t glass_color = 0x1E1E2E;

    for (int y = 0; y < win_h; y++) {
        int py = win_y + y;
        if (py < 0) continue;
        
        uint32_t *row_dest = fb + (py * screen_width + win_x);

        for (int x = 0; x < win_w; x++) {
            int px = win_x + x;
            if (px < 0 || px >= screen_width) continue;

            if ((y < 4) && (x < 4 || x >= win_w - 4)) {
                continue; 
            }

            row_dest[x] = alpha_blend(glass_color, row_dest[x], 180);
        }
    }
}
