#include <stdint.h>
#include "../include/window.h"
#include "../include/process.h"
#include "../include/vbe.h"
static void tm_fill_rounded(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, int r, uint32_t col, int wx, int wy, int ww, int wh) {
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


extern Window terminal_win;
extern Window filemanager_win;
extern Window taskmgr_win;
extern Window settings_win;
extern Window about_win;
extern void window_blit(Window *win);

void taskmanager_handle_click(int mouse_x, int mouse_y) {
    if (!taskmgr_win.visible || taskmgr_win.minimized) return;

    int wx = taskmgr_win.x;
    int wy = taskmgr_win.y;

    if (mouse_x >= wx + taskmgr_win.width - 110 && mouse_x <= wx + taskmgr_win.width - 20 &&
        mouse_y >= wy + 30 && mouse_y <= wy + 55) {
        ProcessInfo *list = process_get_list();
        for (int i = 0; i < MAX_PROCESSES; i++) {
            if (list[i].active && list[i].win && list[i].win->active && list[i].win != &taskmgr_win) {
                process_terminate(list[i].pid);
                if (list[i].win) list[i].win->visible = 0;
                break;
            }
        }
    }
}

static void tm_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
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

void taskmanager_draw(void) {
    if (!taskmgr_win.visible || taskmgr_win.minimized) return;

    window_blit(&taskmgr_win);

    uint32_t *fb = vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = taskmgr_win.x;
    int wy = taskmgr_win.y;
    int ww = taskmgr_win.width;
    int wh = taskmgr_win.height;

    for (int py = wy + 32; py < wy + wh - 4; py++) {
        for (int px = wx + 4; px < wx + ww - 4; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0x0F172A;
            }
        }
    }

    tm_fill_rounded(fb, pitch, wx + 12, wy + 36, 104, 22, 10, 0x1E293B, wx, wy, ww, wh);
    tm_draw_string(wx + 18, wy + 40, "Apps", 0x38BDF8, fb, pitch, wx, wy, ww, wh);
    tm_draw_string(wx + 126, wy + 40, "Processes", 0x94A3B8, fb, pitch, wx, wy, ww, wh);
    tm_fill_rounded(fb, pitch, wx + ww - 96, wy + 35, 84, 24, 11, 0x7F1D1D, wx, wy, ww, wh);
    tm_draw_string(wx + ww - 86, wy + 40, "End task", 0xFCA5A5, fb, pitch, wx, wy, ww, wh);

    tm_draw_string(wx + 16, wy + 70, "Image name", 0x94A3B8, fb, pitch, wx, wy, ww, wh);
    tm_draw_string(wx + ww - 165, wy + 70, "PID", 0x94A3B8, fb, pitch, wx, wy, ww, wh);
    tm_draw_string(wx + ww - 96, wy + 70, "Status", 0x94A3B8, fb, pitch, wx, wy, ww, wh);

    for (int px = wx + 12; px < wx + ww - 12; px++) {
        if (px >= 0 && px < 1920) ((uint32_t*)fb)[(wy + 90) * pitch + px] = 0x334155;
    }

    ProcessInfo *list = process_get_list();
    int row_y = wy + 100;
    int displayed_count = 0;

    for (int i = 0; i < MAX_PROCESSES && row_y < wy + wh - 30; i++) {
        if (list[i].active) {
            tm_fill_rounded(fb, pitch, wx + 12, row_y - 3, ww - 24, 20, 5, 0x162032, wx, wy, ww, wh);
            tm_draw_string(wx + 18, row_y, list[i].name, 0xF8FAFC, fb, pitch, wx, wy, ww, wh);

            char pid_str[16];
            int p = list[i].pid;
            int idx = 0;
            if (p == 0) { pid_str[0] = '0'; pid_str[1] = '\0'; }
            else {
                char rev[16]; int r = 0;
                while (p > 0) { rev[r++] = '0' + (p % 10); p /= 10; }
                while (r > 0) pid_str[idx++] = rev[--r];
                pid_str[idx] = '\0';
            }
            tm_draw_string(wx + ww - 220, row_y, pid_str, 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 140, row_y, "Running", 0x34D399, fb, pitch, wx, wy, ww, wh);
            row_y += 24;
            displayed_count++;
        }
    }

    if (displayed_count == 0) {
        if (terminal_win.visible) {
            tm_fill_rounded(fb, pitch, wx + 12, row_y - 3, ww - 24, 20, 5, 0x162032, wx, wy, ww, wh);
            tm_draw_string(wx + 18, row_y, "terminal.elf", 0xF8FAFC, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 220, row_y, "1", 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 140, row_y, "Running", 0x34D399, fb, pitch, wx, wy, ww, wh);
            row_y += 24;
        }
        if (filemanager_win.visible) {
            tm_fill_rounded(fb, pitch, wx + 12, row_y - 3, ww - 24, 20, 5, 0x1E293B, wx, wy, ww, wh);
            tm_draw_string(wx + 18, row_y, "filemgr.elf", 0xF8FAFC, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 220, row_y, "2", 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 140, row_y, "Running", 0x34D399, fb, pitch, wx, wy, ww, wh);
            row_y += 24;
        }
    }
}
