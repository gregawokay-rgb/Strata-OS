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

static char fm_to_upper(char c) {
    if (c >= 'a' && c <= 'z') return (char)(c - 32);
    return c;
}

static int fm_matches_query(const char *name) {
    if (search_len <= 0) return 1;
    if (!name) return 0;

    int name_len = 0;
    while (name[name_len] != '\0') name_len++;
    if (search_len > name_len) return 0;

    for (int start = 0; start <= name_len - search_len; start++) {
        int matched = 1;
        for (int j = 0; j < search_len; j++) {
            if (fm_to_upper(name[start + j]) != fm_to_upper(search_query[j])) {
                matched = 0;
                break;
            }
        }
        if (matched) return 1;
    }
    return 0;
}

static void fm_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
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
    int start_y = wy + 130;
    int matched_row = 0;

    for (int i = 0; i < file_count && matched_row < 7; i++) {
        char filename[32];
        int size = 0;
        if (fs_get_file_info(i, filename, &size)) {
            if (!fm_matches_query(filename)) continue;

            if (mouse_x >= wx + 150 && mouse_x <= wx + filemanager_win.width - 20 &&
                mouse_y >= start_y + (matched_row * 24) - 4 && mouse_y <= start_y + (matched_row * 24) + 16) {

                if (last_click_file_idx == i && (system_tick_counter - last_click_tick) < 60) {
                    unsigned char content_buf[256];
                    int bytes = fs_read_file(filename, content_buf, 255);
                    if (bytes >= 0) {
                        if (bytes > 255) bytes = 255;
                        content_buf[bytes] = '\0';
                        notepad_spawn(filename, (char*)content_buf);
                    } else {
                        notepad_spawn(filename, "Empty file\n");
                    }
                }
                last_click_file_idx = i;
                last_click_tick = system_tick_counter;
                break;
            }
            matched_row++;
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
    fm_draw_string(wx + 18, wy + 43, "Address: C:\\Strata_os", 0x000000, fb, pitch, wx, wy, ww, wh);

    for (int py = wy + 68; py < wy + 94; py++) {
        for (int px = wx + 140; px < wx + ww - 12; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0xF9F9F9;
            }
        }
    }
    fm_draw_string(wx + 150, wy + 74, "Search:", 0x555555, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 205, wy + 74, search_query, 0x000000, fb, pitch, wx, wy, ww, wh);

    for (int py = wy + 98; py < wy + wh - 10; py++) {
        for (int px = wx + 12; px < wx + 130; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                ((uint32_t*)fb)[py * pitch + px] = 0xF5F5F5;
            }
        }
    }
    fm_draw_string(wx + 18, wy + 106, "Quick access", 0x555555, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 18, wy + 126, "> Desktop", 0x000000, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 18, wy + 146, "> System (C:)", 0x000000, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 18, wy + 166, "> Bin", 0x000000, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 18, wy + 186, usb_msc_is_ready() ? "> Usb: Ready" : "> Usb: None", 0x333333, fb, pitch, wx, wy, ww, wh);

    fm_draw_string(wx + 155, wy + 106, "Name", 0x555555, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + ww - 120, wy + 106, "Size (B)", 0x555555, fb, pitch, wx, wy, ww, wh);

    int file_count = fs_get_file_count();
    int start_y = wy + 130;
    int rendered_rows = 0;

    for (int i = 0; i < file_count && rendered_rows < 7; i++) {
        char filename[32];
        int size = 0;
        if (fs_get_file_info(i, filename, &size)) {
            if (!fm_matches_query(filename)) continue;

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
                while (temp > 0 && r < 15) {
                    rev[r++] = '0' + (temp % 10);
                    temp /= 10;
                }
                while (r > 0) size_str[idx++] = rev[--r];
                size_str[idx] = '\0';
            }
            fm_draw_string(wx + ww - 120, start_y + (rendered_rows * 24), size_str, 0x333333, fb, pitch, wx, wy, ww, wh);
            rendered_rows++;
        }
    }
}
