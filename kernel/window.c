#include "../include/window.h"
#include "../include/vbe.h"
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

static void win_draw_char(int cx, int cy, char c, unsigned int color, uintptr_t *fb, uint32_t pitch) {
    static const unsigned char font[128][8] = {
        ['A'] = {0x18, 0x24, 0x42, 0x42, 0x7E, 0x42, 0x42, 0x00},
        ['B'] = {0x7C, 0x42, 0x42, 0x7C, 0x42, 0x42, 0x7C, 0x00},
        ['C'] = {0x3C, 0x42, 0x40, 0x40, 0x40, 0x42, 0x3C, 0x00},
        ['D'] = {0x78, 0x44, 0x42, 0x42, 0x42, 0x44, 0x78, 0x00},
        ['E'] = {0x7E, 0x40, 0x40, 0x7C, 0x40, 0x40, 0x7E, 0x00},
        ['F'] = {0x7E, 0x40, 0x40, 0x7C, 0x40, 0x40, 0x40, 0x00},
        ['G'] = {0x3C, 0x42, 0x40, 0x4E, 0x42, 0x42, 0x3C, 0x00},
        ['H'] = {0x42, 0x42, 0x42, 0x7E, 0x42, 0x42, 0x42, 0x00},
        ['I'] = {0x3E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x3E, 0x00},
        ['J'] = {0x02, 0x02, 0x02, 0x02, 0x42, 0x42, 0x3C, 0x00},
        ['K'] = {0x42, 0x44, 0x48, 0x70, 0x48, 0x44, 0x42, 0x00},
        ['L'] = {0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x7E, 0x00},
        ['M'] = {0x41, 0x63, 0x55, 0x49, 0x41, 0x41, 0x41, 0x00},
        ['N'] = {0x42, 0x62, 0x52, 0x4A, 0x46, 0x42, 0x42, 0x00},
        ['O'] = {0x3C, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3C, 0x00},
        ['P'] = {0x7C, 0x42, 0x42, 0x7C, 0x40, 0x40, 0x40, 0x00},
        ['Q'] = {0x3C, 0x42, 0x42, 0x42, 0x52, 0x4A, 0x3C, 0x00},
        ['R'] = {0x7C, 0x42, 0x42, 0x7C, 0x48, 0x44, 0x42, 0x00},
        ['S'] = {0x3C, 0x42, 0x40, 0x3C, 0x02, 0x42, 0x3C, 0x00},
        ['T'] = {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},
        ['U'] = {0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3C, 0x00},
        ['V'] = {0x42, 0x42, 0x42, 0x24, 0x24, 0x18, 0x18, 0x00},
        ['W'] = {0x41, 0x41, 0x41, 0x49, 0x55, 0x63, 0x41, 0x00},
        ['X'] = {0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x00, 0x00},
        ['Y'] = {0x42, 0x42, 0x24, 0x18, 0x18, 0x18, 0x18, 0x00},
        ['Z'] = {0x7E, 0x04, 0x08, 0x10, 0x20, 0x40, 0x7E, 0x00},
        ['\\'] = {0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00},
        ['.'] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x60, 0x00},
        [':'] = {0x00, 0x24, 0x24, 0x00, 0x24, 0x24, 0x00, 0x00},
        ['-'] = {0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00},
        ['0'] = {0x3C, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3C, 0x00},
        ['1'] = {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00},
        ['2'] = {0x3C, 0x42, 0x02, 0x1C, 0x20, 0x40, 0x7E, 0x00},
        ['3'] = {0x3C, 0x42, 0x02, 0x1C, 0x02, 0x42, 0x3C, 0x00},
        ['4'] = {0x08, 0x18, 0x28, 0x48, 0x7E, 0x08, 0x08, 0x00},
        ['5'] = {0x7E, 0x40, 0x7C, 0x02, 0x02, 0x42, 0x3C, 0x00},
        ['6'] = {0x3C, 0x40, 0x7C, 0x42, 0x42, 0x42, 0x3C, 0x00},
        ['7'] = {0x7E, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x00},
        ['8'] = {0x3C, 0x42, 0x42, 0x3C, 0x42, 0x42, 0x3C, 0x00},
        ['9'] = {0x3C, 0x42, 0x42, 0x3E, 0x02, 0x02, 0x3C, 0x00},
        [' '] = {0},
    };

    if (c >= 'a' && c <= 'z') c -= 32;
    const unsigned char *glyph = font[(unsigned char)c];

    for (int row = 0; row < 8; row++) {
        unsigned char line = glyph[row];
        for (int col = 0; col < 8; col++) {
            if (line & (1 << (7 - col))) {
                int px = cx + col;
                int py = cy + row;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    ((uint32_t*)fb)[py * pitch + px] = color;
                }
            }
        }
    }
}

void window_blit(Window *win) {
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;

    uint32_t pitch = vbe_get_pitch();

    int wx = win->x;
    int wy = win->y;
    int ww = win->width;
    int wh = win->height;

    // 1. Render clean, professional XFCE-style drop shadow
    for (int y = -4; y <= wh + 6; y++) {
        int py = wy + y;
        if (py < 0 || py >= 1080) continue;
        for (int x = -4; x <= ww + 6; x++) {
            int px = wx + x;
            if (px < 0 || px >= 1920) continue;

            if (x < 0 || x >= ww || y < 0 || y >= wh) {
                int dx = x < 0 ? -x : (x >= ww ? x - ww + 1 : 0);
                int dy = y < 0 ? -y : (y >= wh ? y - wh + 1 : 0);
                int dist = dx > dy ? dx : dy;
                if (dist <= 6) {
                    uint32_t *dest = fb + (py * pitch + px);
                    uint32_t dr = (*dest >> 16) & 0xFF;
                    uint32_t dg = (*dest >> 8) & 0xFF;
                    uint32_t db = *dest & 0xFF;
                    uint32_t sr = dr * (7 - dist) / 8;
                    uint32_t sg = dg * (7 - dist) / 8;
                    uint32_t sb = db * (7 - dist) / 8;
                    *dest = 0xFF000000 | (sr << 16) | (sg << 8) | sb;
                }
            }
        }
    }

    // 2. Render Window Body & Kali-grade Flat Dark Chrome
    for (int y = 0; y < wh; y++) {
        int py = wy + y;
        if (py < 0 || py >= 1080) continue;

        for (int x = 0; x < ww; x++) {
            int px = wx + x;
            if (px < 0 || px >= 1920) continue;

            uint32_t color = 0x1E293B; // Deep Kali slate interior

            // Sharp aesthetic corners
            if ((y < 3 && (x < 3 - y || x >= ww - (3 - y))) ||
                (y >= wh - 3 && (x < y - (wh - 4) || x >= ww - (y - (wh - 4))))) {
                continue;
            }

            // XFCE 1px Window Border Accent
            if (x == 0 || x == ww - 1 || y == 0 || y == wh - 1) {
                color = win->active ? 0x0EA5E9 : 0x475569;
            }
            // Flat Kali dark title bar header (28px height)
            else if (y < 28) {
                color = win->active ? 0x0F172A : 0x1E293B;
            }

            // Minimalist window action buttons (right-aligned)
            if (y >= 7 && y <= 21) {
                if (x >= ww - 24 && x <= ww - 10) color = 0xEF4444;       // Close
                else if (x >= ww - 42 && x <= ww - 28) color = 0x3B82F6;  // Maximize
                else if (x >= ww - 60 && x <= ww - 46) color = 0x10B981;  // Minimize
            }

            fb[py * pitch + px] = color;
        }
    }

    // 3. Draw Clean Title Text
    int title_x = wx + 14;
    int title_y = wy + 9;
    for (int i = 0; win->title[i] != '\0' && title_x < wx + ww - 80; i++) {
        win_draw_char(title_x, title_y, win->title[i], 0xF8FAFC, (uintptr_t*)fb, pitch);
        title_x += 8;
    }
}
