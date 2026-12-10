#include <stdint.h>
#include "../include/window.h"
#include "../include/process.h"
#include "../include/vbe.h"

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

static void tm_draw_char(int cx, int cy, char c, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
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
        ['K'] = {0x42, 0x44, 0x48, 0x70, 0x48, 0x44, 0x42, 0x00},
        ['L'] = {0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x7E, 0x00},
        ['M'] = {0x41, 0x63, 0x55, 0x49, 0x41, 0x41, 0x41, 0x00},
        ['N'] = {0x42, 0x62, 0x52, 0x4A, 0x46, 0x42, 0x42, 0x00},
        ['O'] = {0x3C, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3C, 0x00},
        ['P'] = {0x7C, 0x42, 0x42, 0x7C, 0x40, 0x40, 0x40, 0x00},
        ['R'] = {0x7C, 0x42, 0x42, 0x7C, 0x48, 0x44, 0x42, 0x00},
        ['S'] = {0x3C, 0x42, 0x40, 0x3C, 0x02, 0x42, 0x3C, 0x00},
        ['T'] = {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},
        ['U'] = {0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3C, 0x00},
        ['V'] = {0x42, 0x42, 0x42, 0x24, 0x24, 0x18, 0x18, 0x00},
        [' '] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    };

    if (c >= 'a' && c <= 'z') c -= 32;
    unsigned char *glyph = (unsigned char *)font[(unsigned char)c];

    for (int row = 0; row < 8; row++) {
        unsigned char line = glyph[row];
        for (int col = 0; col < 8; col++) {
            if (line & (1 << (7 - col))) {
                int px = cx + col;
                int py = cy + row;
                if (px >= wx + 4 && px < wx + ww - 4 && py >= wy + 32 && py < wy + wh - 4) {
                    if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                        ((uint32_t*)fb)[py * pitch + px] = color;
                    }
                }
            }
        }
    }
}

static void tm_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
    while (*str) {
        tm_draw_char(x, y, *str, color, fb, pitch, wx, wy, ww, wh);
        x += 8;
        str++;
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
                ((uint32_t*)fb)[py * pitch + px] = 0xFFFFFF;
            }
        }
    }

    tm_draw_string(wx + 16, wy + 40, "APPLICATIONS", 0x000080, fb, pitch, wx, wy, ww, wh);
    tm_draw_string(wx + 150, wy + 40, "PROCESSES", 0x555555, fb, pitch, wx, wy, ww, wh);
    tm_draw_string(wx + ww - 100, wy + 40, "END TASK", 0xCC0000, fb, pitch, wx, wy, ww, wh);

    tm_draw_string(wx + 16, wy + 70, "IMAGE NAME", 0x555555, fb, pitch, wx, wy, ww, wh);
    tm_draw_string(wx + ww - 220, wy + 70, "PID", 0x555555, fb, pitch, wx, wy, ww, wh);
    tm_draw_string(wx + ww - 140, wy + 70, "STATUS", 0x555555, fb, pitch, wx, wy, ww, wh);

    for (int px = wx + 12; px < wx + ww - 12; px++) {
        if (px >= 0 && px < 1920) ((uint32_t*)fb)[(wy + 90) * pitch + px] = 0xCCCCCC;
    }

    ProcessInfo *list = process_get_list();
    int row_y = wy + 100;
    int displayed_count = 0;

    for (int i = 0; i < MAX_PROCESSES && row_y < wy + wh - 30; i++) {
        if (list[i].active) {
            tm_draw_string(wx + 16, row_y, list[i].name, 0x000000, fb, pitch, wx, wy, ww, wh);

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
            tm_draw_string(wx + ww - 220, row_y, pid_str, 0x000000, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 140, row_y, "RUNNING", 0x008000, fb, pitch, wx, wy, ww, wh);
            row_y += 24;
            displayed_count++;
        }
    }

    if (displayed_count == 0) {
        if (terminal_win.visible) {
            tm_draw_string(wx + 16, row_y, "TERMINAL.ELF", 0x000000, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 220, row_y, "1", 0x000000, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 140, row_y, "RUNNING", 0x008000, fb, pitch, wx, wy, ww, wh);
            row_y += 24;
        }
        if (filemanager_win.visible) {
            tm_draw_string(wx + 16, row_y, "FILEMGR.ELF", 0x000000, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 220, row_y, "2", 0x000000, fb, pitch, wx, wy, ww, wh);
            tm_draw_string(wx + ww - 140, row_y, "RUNNING", 0x008000, fb, pitch, wx, wy, ww, wh);
            row_y += 24;
        }
    }
}
