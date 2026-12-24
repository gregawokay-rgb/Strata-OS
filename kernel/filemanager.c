#include <stddef.h>
#include <stdint.h>
#include "../include/window.h"
#include "../include/fs.h"
#include "../include/usb.h"
#include "../include/vbe.h"

static void fm_fill_rounded(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, int r, uint32_t col, int wx, int wy, int ww, int wh) {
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

static void fm_blend_rect(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, uint32_t col, uint8_t alpha, int wx, int wy, int ww, int wh) {
    if (!fb || w <= 0 || h <= 0) return;
    for (int dy = 0; dy < h; dy++) {
        int py = y0 + dy;
        if (py < wy + 32 || py >= wy + wh - 4 || py < 0 || py >= 1080) continue;
        uint32_t *row = fb + (size_t)py * pitch;
        for (int dx = 0; dx < w; dx++) {
            int px = x0 + dx;
            if (px < wx + 4 || px >= wx + ww - 4 || px < 0 || px >= 1920) continue;
            row[px] = vbe_blend_pixel(col, row[px], alpha);
        }
    }
}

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

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = filemanager_win.x;
    int wy = filemanager_win.y;
    int ww = filemanager_win.width;
    int wh = filemanager_win.height;

    /* Translucent frosted-glass backdrop + neon accent trim */
    fm_blend_rect(fb, pitch, wx + 4, wy + 32, ww - 8, wh - 36, 0x0F172A, 215, wx, wy, ww, wh);
    fm_blend_rect(fb, pitch, wx + 12, wy + 64, ww - 24, 1, 0x38BDF8, 125, wx, wy, ww, wh);

    /* Address & search pills */
    fm_fill_rounded(fb, pitch, wx + 12, wy + 38, ww - 24, 23, 7, 0x1E293B, wx, wy, ww, wh);
    fm_draw_string(wx + 20, wy + 43, "Address: C:\\Strata_os", 0x7DD3FC, fb, pitch, wx, wy, ww, wh);

    fm_fill_rounded(fb, pitch, wx + 140, wy + 70, ww - 152, 24, 7, 0x1E293B, wx, wy, ww, wh);
    fm_draw_string(wx + 150, wy + 76, "Search:", 0x94A3B8, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 208, wy + 76, search_len > 0 ? search_query : "(type to filter)",
                   search_len > 0 ? 0xF8FAFC : 0x64748B, fb, pitch, wx, wy, ww, wh);

    /* Left sidebar */
    int usb_ready = usb_msc_is_ready();
    fm_fill_rounded(fb, pitch, wx + 12, wy + 100, 118, (wh - 112 > 0 ? wh - 112 : 0), 8, 0x111827, wx, wy, ww, wh);
    fm_draw_string(wx + 20, wy + 108, "Quick access", 0x94A3B8, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 20, wy + 128, "> Desktop", 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 20, wy + 148, "> System (C:)", 0x38BDF8, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 20, wy + 168, "> Bin", 0xE2E8F0, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + 20, wy + 188, usb_ready ? "> Usb: Ready" : "> Usb: None",
                   usb_ready ? 0x34D399 : 0x94A3B8, fb, pitch, wx, wy, ww, wh);

    /* Column header pill */
    fm_fill_rounded(fb, pitch, wx + 146, wy + 100, ww - 158, 22, 6, 0x1E293B, wx, wy, ww, wh);
    fm_draw_string(wx + 155, wy + 105, "Name", 0x93C5FD, fb, pitch, wx, wy, ww, wh);
    fm_draw_string(wx + ww - 120, wy + 105, "Size (B)", 0x93C5FD, fb, pitch, wx, wy, ww, wh);

    int file_count = fs_get_file_count();
    int start_y = wy + 130;
    int rendered_rows = 0;

    for (int i = 0; i < file_count && rendered_rows < 7; i++) {
        char filename[32];
        int size = 0;
        if (fs_get_file_info(i, filename, &size)) {
            if (!fm_matches_query(filename)) continue;

            fm_fill_rounded(fb, pitch, wx + 146, start_y + (rendered_rows * 24) - 3, ww - 158, 20, 6,
                            (rendered_rows % 2 == 0) ? 0x162032 : 0x1E293B, wx, wy, ww, wh);
            fm_draw_string(wx + 155, start_y + (rendered_rows * 24), filename, 0xF8FAFC, fb, pitch, wx, wy, ww, wh);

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
            fm_draw_string(wx + ww - 120, start_y + (rendered_rows * 24), size_str, 0xCBD5E1, fb, pitch, wx, wy, ww, wh);
            rendered_rows++;
        }
    }

    if (rendered_rows == 0) {
        fm_draw_string(wx + 158, start_y + 8, "No matching files", 0x94A3B8, fb, pitch, wx, wy, ww, wh);
    }
}
