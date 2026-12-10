#include <stdint.h>
#include "../include/window.h"
#include "../include/fs.h"
#include "../include/vbe.h"

#define MAX_NOTEPADS 8

typedef struct {
    Window win;
    char text[256];
    int len;
    char filename[32];
    int save_timer;
    int used;
} NotepadInstance;

static NotepadInstance notepad_pool[MAX_NOTEPADS];

void notepad_pool_init(void) {
    for (int i = 0; i < MAX_NOTEPADS; i++) {
        notepad_pool[i].used = 0;
        notepad_pool[i].len = 0;
        notepad_pool[i].save_timer = 0;
        notepad_pool[i].filename[0] = '\0';
        notepad_pool[i].text[0] = '\0';
    }
}

Window* notepad_spawn(const char *filename, const char *content) {
    NotepadInstance *target = 0;
    for (int i = 0; i < MAX_NOTEPADS; i++) {
        if (!notepad_pool[i].used) {
            target = &notepad_pool[i];
            target->used = 1;
            break;
        }
    }
    if (!target) target = &notepad_pool[0];

    int i = 0;
    while (filename && filename[i] && i < 31) { target->filename[i] = filename[i]; i++; }
    target->filename[i] = '\0';

    i = 0;
    while (content && content[i] && i < 255) { target->text[i] = content[i]; i++; }
    target->text[i] = '\0';
    target->len = i;
    target->save_timer = 0;

    char title_buf[64] = "NOTEPAD - ";
    int t = 0; while(title_buf[t]) t++;
    int f = 0; while(target->filename[f] && t < 60) title_buf[t++] = target->filename[f++];
    title_buf[t] = '\0';

    static int spawn_count = 0;
    int start_x = 120 + (spawn_count * 30) % 350;
    int start_y = 100 + (spawn_count * 30) % 200;

    window_create(&target->win, start_x, start_y, 500, 350, title_buf);
    target->win.visible = 1;
    target->win.minimized = 0;
    spawn_count++;

    return &target->win;
}

void notepad_handle_key_for_window(Window *win, char c) {
    for (int i = 0; i < MAX_NOTEPADS; i++) {
        if (notepad_pool[i].used && &notepad_pool[i].win == win) {
            NotepadInstance *np = &notepad_pool[i];
            if (c == 19 || c == 3) {
                fs_write_file(np->filename, (unsigned char*)np->text, np->len);
                np->save_timer = 90;
                return;
            }
            if (c == '\b' && np->len > 0) {
                np->text[--np->len] = '\0';
            } else if (c >= 32 && c <= 126 && np->len < 254) {
                np->text[np->len++] = c;
                np->text[np->len] = '\0';
            }
            break;
        }
    }
}

static void np_draw_char(int cx, int cy, char c, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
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
        ['+'] = {0x00, 0x10, 0x10, 0x7C, 0x10, 0x10, 0x00, 0x00},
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
                        fb[py * pitch + px] = color;
                    }
                }
            }
        }
    }
}

static void np_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
    while (*str) {
        np_draw_char(x, y, *str, color, fb, pitch, wx, wy, ww, wh);
        x += 8;
        str++;
    }
}

void notepad_draw_instance(Window *win) {
    NotepadInstance *np = 0;
    for (int i = 0; i < MAX_NOTEPADS; i++) {
        if (notepad_pool[i].used && &notepad_pool[i].win == win) {
            np = &notepad_pool[i];
            break;
        }
    }
    if (!np || !win->visible || win->minimized) return;

    window_blit(win);

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = win->x;
    int wy = win->y;
    int ww = win->width;
    int wh = win->height;

    for (int py = wy + 32; py < wy + wh - 4; py++) {
        for (int px = wx + 4; px < wx + ww - 4; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                fb[py * pitch + px] = 0xFFFFFF;
            }
        }
    }

    char header[64] = "EDITING: ";
    int h = 0; while(header[h]) h++;
    int f = 0; while(np->filename[f] && h < 50) header[h++] = np->filename[f++];
    if (np->save_timer > 0) {
        const char *s = " [SAVED]";
        int si = 0; while(s[si] && h < 63) header[h++] = s[si++];
        np->save_timer--;
    }
    header[h] = '\0';

    np_draw_string(wx + 12, wy + 40, header, np->save_timer > 0 ? 0x008000 : 0x555555, fb, pitch, wx, wy, ww, wh);

    int cx = wx + 14, cy = wy + 68;
    for (int i = 0; i < np->len; i++) {
        char c = np->text[i];
        if (c == '\n') { cx = wx + 14; cy += 16; }
        else {
            np_draw_char(cx, cy, c, 0x000000, fb, pitch, wx, wy, ww, wh);
            cx += 8;
            if (cx > wx + ww - 24) { cx = wx + 14; cy += 16; }
        }
    }
}
