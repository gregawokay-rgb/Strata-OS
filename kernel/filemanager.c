#include <stdint.h>
#include "../include/window.h"
#include "../include/fs.h"
#include "../include/usb.h"
#include "../include/vbe.h"

extern Window filemanager_win;
extern Window* notepad_spawn(const char *filename, const char *content);
extern void window_blit(Window *win);

static char search_query[32] = "";
static int search_len = 0;
static int last_click_file_idx = -1;
static unsigned int last_click_tick = 0;
static unsigned int system_tick_counter = 0;

static void fm_draw_char(int cx, int cy, char c, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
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

static void fm_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
    while (*str) {
        fm_draw_char(x, y, *str, color, fb, pitch, wx, wy, ww, wh);
        x += 8;
        str++;
    }
}

void filemanager_handle_key(char c) {
    if (!filemanager_win.visible || filemanager_win.minimized) return;

    if (c == '\b' && search_len > 0) {
        search_query[--search_len] = '\0';
    } else if (c >= 32 && c <= 126 && search_len < 30) {
        search_query[search_len++] = c;
        search_query[search_len] = '\0';
    }
}

void filemanager_handle_click(int mouse_x, int mouse_y) {
    if (!filemanager_win.visible || filemanager_win.minimized) return;

    int wx = filemanager_win.x;
    int wy = filemanager_win.y;

    int file_count = fs_get_file_count();
    int start_y = wy + 125;

    for (int i = 0; i < file_count && i < 8; i++) {
        char filename[32];
        int size = 0;
        if (fs_get_file_info(i, filename, &size)) {
            if (mouse_x >= wx + 150 && mouse_x <= wx + filemanager_win.width - 20 &&
                mouse_y >= start_y + (i * 24) - 2 && mouse_y <= start_y + (i * 24) + 18) {

                if (last_click_file_idx == i && (system_tick_counter - last_click_tick) < 60) {
                    unsigned char content_buf[256];
                    int bytes = fs_read_file(filename, content_buf, 255);
                    if (bytes >= 0) {
                        notepad_spawn(filename, (char*)content_buf);
                    } else {
                        notepad_spawn(filename, "Empty File\n");
                    }
                }
                last_click_file_idx = i;
                last_click_tick = system_tick_counter;
                break;
            }
        }
    }
}

void filemanager_draw(void) {
    system_tick_counter++;
    if (!filemanager_win.visible || filemanager_win.minimized) return;

    window_blit(&filemanager_win);

    uint32_t *fb = vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = filemanager_win.x;
    int wy = filemanager_win.y;
    int ww = filemanager_win.width;
    int wh = filemanager_win.height;

    for (int py = wy + 32; py < wy + wh - 4; py++) {
        for (int px = wx + 4; px < wx + ww - 4; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0xFFFFFF;
            }
        }
    }

    for (int py = wy + 38; py < wy + 62; py++) {
        for (int px = wx + 12; px < wx + ww - 12; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0xE0E0E0;
            }
        }
    }
    fm_draw_string(wx + 18, wy + 44, "ADDRESS: C:\\STRATA_OS", 0x000000, fb, pitch, wx, wy, ww, wh);

    for (int py = wy + 68; py < wy + 94; py++) {
        for (int px = wx + 140; px < wx + ww - 12; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0xF9F9F9;
            }
        }
    }
    fm_draw_string(wx + 150, wy + 76, "SEARCH: ", 0x555555, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 220, wy + 76, search_query, 0x000000, fb, pitch, wx, wy, ww, wh);

    for (int py = wy + 98; py < wy + wh - 10; py++) {
        for (int px = wx + 12; px < wx + 130; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0xF5F5F5;
            }
        }
    }
    fm_draw_string(wx + 18, wy + 106, "QUICK ACCESS", 0x555555, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 18, wy + 126, "> DESKTOP", 0x000000, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 18, wy + 146, "> SYSTEM (C:)", 0x000000, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 18, wy + 166, "> BIN", 0x000000, fb, pitch, wx, wy, ww, wh);
      fm_draw_string(wx + 18, wy + 186, usb_msc_is_ready() ? "> USB: READY" : "> USB: NONE", 0x333333, fb, pitch, wx, wy, ww, wh);

    fm_draw_string(wx + 155, wy + 106, "NAME", 0x555555, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + ww - 120, wy + 106, "SIZE (B)", 0x555555, fb, pitch, wx, wy, ww, wh);

    int file_count = fs_get_file_count();
    int start_y = wy + 130;
    int rendered_rows = 0;

    for (int i = 0; i < file_count && rendered_rows < 7; i++) {
        char filename[32];
        int size = 0;
        if (fs_get_file_info(i, filename, &size)) {
            fm_draw_string(wx + 155, start_y + (rendered_rows * 24), filename, 0x000000, fb, pitch, wx, wy, ww, wh);

            char size_str[16];
            int temp = size;
            int idx = 0;
            if (temp == 0) {
                size_str[0] = '0';
                size_str[1] = '\0';
            } else {
                char rev[16];
                int r = 0;
                while (temp > 0) {
                    rev[r++] = '0' + (temp % 10);
                    temp /= 10;
                }
                while (r > 0) {
                    size_str[idx++] = rev[--r];
                }
                size_str[idx] = '\0';
            }
            fm_draw_string(wx + ww - 120, start_y + (rendered_rows * 24), size_str, 0x555555, fb, pitch, wx, wy, ww, wh);
            rendered_rows++;
        }
    }
}
