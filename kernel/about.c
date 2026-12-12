#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"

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
                ((uint32_t*)fb)[py * pitch + px] = 0xC0C0C0;
            }
        }
    }

    about_draw_string(wx + 16, wy + 40,  "=================================", 0x000000, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 16, wy + 56,  "Strata operating system", 0x000080, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 16, wy + 72,  "=================================", 0x000000, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 16, wy + 100, "Version: 1.0.4-release (64-bit)", 0x000000, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 16, wy + 120, "Kernel: Preemptive multitasking", 0x000000, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 16, wy + 140, "Gui: Custom VBE window manager", 0x000000, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 16, wy + 160, "Storage: FAT16 / disk driver active", 0x000000, fb, pitch, wx, wy, ww, wh);
    about_draw_string(wx + 16, wy + 200, "Inspired by classic Win95/Unix designs.", 0x444444, fb, pitch, wx, wy, ww, wh);
}
