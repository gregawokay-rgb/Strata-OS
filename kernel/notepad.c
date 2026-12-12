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
    if (i == 0) {
        const char *def = "untitled.txt";
        int d = 0;
        while (def[d] && d < 31) { target->filename[d] = def[d]; d++; }
        i = d;
    }
    target->filename[i] = '\0';

    i = 0;
    while (content && content[i] && i < 255) { target->text[i] = content[i]; i++; }
    target->text[i] = '\0';
    target->len = i;
    target->save_timer = 0;

    char title_buf[64] = "Notepad - ";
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
    if (!win) return;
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

static void np_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch, int wx, int wy, int ww, int wh) {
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

void notepad_draw_instance(Window *win) {
    if (!win || !win->visible || win->minimized) return;

    NotepadInstance *np = 0;
    for (int i = 0; i < MAX_NOTEPADS; i++) {
        if (notepad_pool[i].used && &notepad_pool[i].win == win) {
            np = &notepad_pool[i];
            break;
        }
    }
    if (!np) return;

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

    char header[64] = "Editing: ";
    int h = 0; while(header[h]) h++;
    int f = 0; while(np->filename[f] && h < 50) header[h++] = np->filename[f++];
    if (np->save_timer > 0) {
        const char *s = " [Saved]";
        int si = 0; while(s[si] && h < 63) header[h++] = s[si++];
        np->save_timer--;
    }
    header[h] = '\0';

    np_draw_string(wx + 12, wy + 39, header, np->save_timer > 0 ? 0x008000 : 0x555555, fb, pitch, wx, wy, ww, wh);

    int cx = wx + 14, cy = wy + 68;
    int clip_x1 = wx + 4;
    int clip_y1 = wy + 32;
    int clip_x2 = wx + ww - 20;
    int clip_y2 = wy + wh - 4;

    for (int i = 0; i < np->len; i++) {
        char c = np->text[i];
        if (c == '\n') {
            cx = wx + 14;
            cy += 16;
        } else {
            if (cx >= clip_x2) {
                cx = wx + 14;
                cy += 16;
            }
            cx += vbe_draw_term_text(cx, cy, c, 0x000000, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
        }
    }
}
