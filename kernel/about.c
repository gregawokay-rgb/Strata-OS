#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
static void about_fill_rounded(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, int r, uint32_t col, int wx, int wy, int ww, int wh) {
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    int r2 = r * r;
    for (int dy = 0; dy < h; dy++) {
        int py = y0 + dy;
        if (py < wy + 32 || py >= wy + wh - 4 || py < 0 || py >= 1080) continue;
        for (int dx = 0; dx < w; dx++) {
            int px = x0 + dx;
            if (px < wx + 4 || px >= wx + ww - 4 || px < 0 || px >= 1920) continue;
            int cx = 0;
            if (dx < r) cx = r - dx;
            else if (dx >= w - r) cx = dx - (w - 1 - r);
            int cy = 0;
            if (dy < r) cy = r - dy;
            else if (dy >= h - r) cy = dy - (h - 1 - r);
            if (cx > 0 && cy > 0 && (cx * cx + cy * cy) > r2) continue;
            fb[(size_t)py * pitch + (size_t)px] = col;
        }
    }
}


extern Window about_win;

static void about_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
    if (!str) return;
    int cx = x;
    int clip_x1 = wx + 4;
    int clip_y1 = wy + 32;
    int clip_x2 = wx + ww - 4;
    int clip_y2 = wy + wh - 4;
    for (int i = 0; str[i] != '\0'; i++) {
        if (cx >= clip_x2) break;
        cx += vbe_draw_term_text(cx, y, str[i], color, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    }
}

void about_draw(void) {
    if (!about_win.visible || about_win.minimized) return;

    window_blit(&about_win);

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = about_win.x;
    int wy = about_win.y;
    int ww = about_win.width;
    int wh = about_win.height;

    for (int py = wy + 32; py < wy + wh - 4; py++) {
        for (int px = wx + 4; px < wx + ww - 4; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0x0F172A;
            }
        }
    }

    about_fill_rounded(fb, pitch, wx + 12, wy + 38, ww - 24, 38, 10, 0x1E293B, wx, wy, ww, wh);
    about_draw_string(wx + 22, wy + 49, "Strata Operating System", 0x38BDF8, fb, pitch, wx, wy, ww, wh);

    about_fill_rounded(fb, pitch, wx + 12, wy + 86, ww - 24, 96, 10, 0x162032, wx, wy, ww, wh);
    about_draw_string(wx + 22, wy + 98,  "Version: 1.0.4-release (64-bit)", 0xF8FAFC, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 22, wy + 118, "Kernel: Preemptive multitasking", 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 22, wy + 138, "GUI: Custom VBE window manager", 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 22, wy + 158, "Storage: FAT16 / disk driver active", 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 22, wy + 196, "Modernized dark-slate desktop environment.", 0x94A3B8, fb, pitch, wx, wy, ww, wh);
}
