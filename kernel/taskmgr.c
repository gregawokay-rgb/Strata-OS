#include <stddef.h>
#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"

extern Window taskmgr_win;

static int tm_text_width(const char *str) {
    if (!str) return 0;
    int w = 0;
    for (int i = 0; str[i] != '\0'; i++) {
        w += vbe_draw_term_text(0, 0, str[i], 0, 0, 0, 0, 0, 0, 0);
    }
    return w;
}

static void tm_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch,
                           int clip_x1, int clip_y1, int clip_x2, int clip_y2) {
    if (!str) return;
    int cx = x;
    for (int i = 0; str[i] != '\0'; i++) {
        if (cx >= clip_x2) break;
        cx += vbe_draw_term_text(cx, y, str[i], color, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    }
}

static void tm_blend_rect(int x, int y, int w, int h, uint32_t color, uint8_t alpha, uint32_t *fb, uint32_t pitch,
                          int clip_x1, int clip_y1, int clip_x2, int clip_y2) {
    if (!fb || w <= 0 || h <= 0) return;
    int x0 = x < clip_x1 ? clip_x1 : x;
    int y0 = y < clip_y1 ? clip_y1 : y;
    int x1 = (x + w) > clip_x2 ? clip_x2 : (x + w);
    int y1 = (y + h) > clip_y2 ? clip_y2 : (y + h);
    uint32_t _a = (uint32_t)(alpha);
    if (_a > 0U) {
        int _ys = (y0) < 0 ? 0 : (y0);
        int _ye = (y1) > 1080 ? 1080 : (y1);
        int _xs = (x0) < 0 ? 0 : (x0);
        int _xe = (x1) > 1920 ? 1920 : (x1);
        if (_a == 255U) {
            uint32_t _solid = 0xFF000000U | ((color) & 0x00FFFFFFU);
            for (int py = _ys; py < _ye; py++) {
                uint32_t *row = fb + (size_t)py * pitch;
                for (int px = _xs; px < _xe; px++) row[px] = _solid;
            }
        } else {
            uint32_t _inv = 255U - _a;
            uint32_t _c = (color);
            uint32_t _rf = ((_c >> 16) & 0xFFU) * _a;
            uint32_t _gf = ((_c >> 8) & 0xFFU) * _a;
            uint32_t _bf = (_c & 0xFFU) * _a;
            for (int py = _ys; py < _ye; py++) {
                uint32_t *row = fb + (size_t)py * pitch;
                for (int px = _xs; px < _xe; px++) {
                    uint32_t _bg = row[px];
                    uint32_t _pr = _rf + ((_bg >> 16) & 0xFFU) * _inv;
                    uint32_t _pg = _gf + ((_bg >> 8) & 0xFFU) * _inv;
                    uint32_t _pb = _bf + (_bg & 0xFFU) * _inv;
                    uint32_t _r = (_pr + 1U + (_pr >> 8)) >> 8;
                    uint32_t _g = (_pg + 1U + (_pg >> 8)) >> 8;
                    uint32_t _b = (_pb + 1U + (_pb >> 8)) >> 8;
                    row[px] = 0xFF000000U | (_r << 16) | (_g << 8) | _b;
                }
            }
        }
    }
}

static void tm_draw_fitted_pill(int x, int y, int h, const char *label, int active,
                                uint32_t fill_col, uint32_t rim_col, uint32_t text_col,
                                uint8_t alpha, uint32_t *fb, uint32_t pitch,
                                int clip_x1, int clip_y1, int clip_x2, int clip_y2) {
    int pad_x = 10;
    int text_w = tm_text_width(label);
    int w = text_w + pad_x * 2;
    if (w < 24) w = 24;
    int r = h / 2;
    if (r < 4) r = 4;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    int r2 = r * r;

    int x0 = x < clip_x1 ? clip_x1 : x;
    int y0 = y < clip_y1 ? clip_y1 : y;
    int x1 = (x + w) > clip_x2 ? clip_x2 : (x + w);
    int y1 = (y + h) > clip_y2 ? clip_y2 : (y + h);

    for (int py = y0; py < y1; py++) {
        if (py < 0 || py >= 1080) continue;
        int dy = py - y;
        uint32_t *row = fb + (size_t)py * pitch;
        for (int px = x0; px < x1; px++) {
            if (px < 0 || px >= 1920) continue;
            int dx = px - x;
            int cx = 0;
            if (dx < r) cx = r - dx;
            else if (dx >= w - r) cx = dx - (w - 1 - r);
            int cy = 0;
            if (dy < r) cy = r - dy;
            else if (dy >= h - r) cy = dy - (h - 1 - r);

            if (cx > 0 && cy > 0) {
                int d2 = cx * cx + cy * cy;
                int outer2 = (r + 1) * (r + 1);
                if (d2 > outer2) continue;
                if (d2 > r2) {
                    uint8_t edge_a = active ? 160 : 110;
                    row[px] = vbe_blend_pixel(rim_col, row[px], edge_a);
                    continue;
                }
            }

            uint32_t col = fill_col;
            uint8_t a = alpha;
            if (active && (py == y || py == y + h - 1 || px == x || px == x + w - 1)) {
                col = rim_col;
                a = 210;
            }
            row[px] = vbe_blend_pixel(col, row[px], a);
        }
    }

    int text_y = y + (h - 12) / 2;
    if (text_y < y + 2) text_y = y + 2;
    tm_draw_string(x + pad_x, text_y, label, text_col, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
}

typedef struct {
    const char *name;
    const char *pid;
    const char *cpu;
    const char *mem;
    const char *state;
    int healthy;
} TmProcessRow;

static const TmProcessRow tm_rows[] = {
    { "System idle",  "00", "78%", "24 KB",   "Idle",    0 },
    { "kernel.elf",   "01", "14%", "2048 KB", "Active",  1 },
    { "terminal.exe", "02", "3%",  "1024 KB", "Running", 1 },
    { "taskmgr.exe",  "03", "2%",  "512 KB",  "Running", 1 },
    { "notepad.exe",  "04", "1%",  "768 KB",  "Running", 1 },
    { "explorer.exe", "05", "2%",  "1536 KB", "Running", 1 }
};

void taskmanager_draw(void) {
    if (!taskmgr_win.visible || taskmgr_win.minimized) return;

    uint32_t *fb = vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = taskmgr_win.x;
    int wy = taskmgr_win.y;
    int ww = taskmgr_win.width;
    int wh = taskmgr_win.height;

    int cx = wx + 4;
    int cy = wy + 32;
    int cw = ww - 8;
    int ch = wh - 36;
    if (cw <= 0 || ch <= 0) return;

    int clip_x1 = cx;
    int clip_y1 = cy;
    int clip_x2 = cx + cw;
    int clip_y2 = cy + ch;

    /* Frosted dark-slate glass backdrop */
    tm_blend_rect(cx, cy, cw, ch, 0x0F172A, 215, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);

    /* Top explorer tab strip with text-fitted pills */
    tm_blend_rect(cx + 8, cy + 6, cw - 16, 30, 0x1E293B, 165, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);

    int tab_x = cx + 14;
    const char *tabs[3] = { "Applications", "Processes", "Performance" };
    for (int t = 0; t < 3; t++) {
        int active = (t == 0);
        tm_draw_fitted_pill(tab_x, cy + 10, 22, tabs[t], active,
                            active ? 0x0284C7 : 0x0F172A,
                            active ? 0x7DD3FC : 0x475569,
                            active ? 0xF8FAFC : 0x94A3B8,
                            active ? 235 : 175,
                            fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
        tab_x += tm_text_width(tabs[t]) + 28;
    }

    /* Column header bar + cyan rule */
    int hdr_y = cy + 44;
    tm_blend_rect(cx + 8, hdr_y, cw - 16, 20, 0x1E293B, 140, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    tm_blend_rect(cx + 8, hdr_y + 20, cw - 16, 1, 0x38BDF8, 130, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);

    tm_draw_string(cx + 16, hdr_y + 4, "Image name", 0x93C5FD, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    tm_draw_string(cx + 152, hdr_y + 4, "PID", 0x93C5FD, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    tm_draw_string(cx + 196, hdr_y + 4, "CPU%", 0x93C5FD, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    tm_draw_string(cx + 246, hdr_y + 4, "Mem usage", 0x93C5FD, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    tm_draw_string(cx + 336, hdr_y + 4, "Status", 0x93C5FD, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);

    /* Process rows with text-fitted status pills */
    int row_y = hdr_y + 26;
    int num_rows = (int)(sizeof(tm_rows) / sizeof(tm_rows[0]));
    for (int i = 0; i < num_rows; i++) {
        if (row_y + 22 > clip_y2) break;
        if ((i % 2) == 0) {
            tm_blend_rect(cx + 8, row_y - 1, cw - 16, 22, 0x1E293B, 95, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
        }
        tm_draw_string(cx + 16, row_y + 3, tm_rows[i].name, 0xF1F5F9, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
        tm_draw_string(cx + 152, row_y + 3, tm_rows[i].pid, 0x94A3B8, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
        tm_draw_string(cx + 196, row_y + 3, tm_rows[i].cpu, 0xE2E8F0, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
        tm_draw_string(cx + 246, row_y + 3, tm_rows[i].mem, 0xCBD5E1, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);

        tm_draw_fitted_pill(cx + 336, row_y, 18, tm_rows[i].state, tm_rows[i].healthy,
                            tm_rows[i].healthy ? 0x065F46 : 0x334155,
                            tm_rows[i].healthy ? 0x34D399 : 0x64748B,
                            tm_rows[i].healthy ? 0xA7F3D0 : 0xCBD5E1,
                            215, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);

        row_y += 24;
    }
}
