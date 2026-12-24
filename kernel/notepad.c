#include <stdint.h>
#include "../include/window.h"
#include "../include/fs.h"
#include "../include/vbe.h"

static void np_fill_rounded(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, int r, uint32_t col, int wx, int wy, int ww, int wh) {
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

static void np_blend_rect(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, uint32_t col, uint8_t alpha, int wx, int wy, int ww, int wh) {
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

    /* Translucent frosted-glass canvas + neon accent line */
    np_blend_rect(fb, pitch, wx + 4, wy + 32, ww - 8, wh - 36, 0x0F172A, 215, wx, wy, ww, wh);
    np_blend_rect(fb, pitch, wx + 12, wy + 60, ww - 24, 1, 0x38BDF8, 125, wx, wy, ww, wh);

    /* Frosted editor card area & subtle footer strip */
    int footer_y = wy + wh - 28;
    int editor_h = (footer_y - 6) - (wy + 64);
    if (editor_h > 16) {
        np_fill_rounded(fb, pitch, wx + 12, wy + 64, ww - 24, editor_h, 8, 0x020617, wx, wy, ww, wh);
    }
    np_fill_rounded(fb, pitch, wx + 12, footer_y, ww - 24, 20, 6, 0x1E293B, wx, wy, ww, wh);

    char header[64] = "Editing: ";
    int h = 0; while(header[h]) h++;
    int f = 0; while(np->filename[f] && h < 50) header[h++] = np->filename[f++];
    int saved_now = (np->save_timer > 0);
    if (saved_now) {
        const char *s = " [Saved]";
        int si = 0; while(s[si] && h < 63) header[h++] = s[si++];
        np->save_timer--;
    }
    header[h] = '\0';

    np_fill_rounded(fb, pitch, wx + 12, wy + 36, ww - 24, 22, 7, 0x1E293B, wx, wy, ww, wh);
    np_draw_string(wx + 20, wy + 41, header, saved_now ? 0x34D399 : 0x7DD3FC, fb, pitch, wx, wy, ww, wh);

    /* Footer character counter & save hint */
    char stats[48];
    int si = 0;
    const char *prefix = "Chars: ";
    while (prefix[si] && si < 47) { stats[si] = prefix[si]; si++; }
    int val = np->len;
    char num_buf[8];
    int ni = 0;
    if (val == 0) {
        num_buf[ni++] = '0';
    } else {
        while (val > 0 && ni < 7) {
            num_buf[ni++] = (char)('0' + (val % 10));
            val /= 10;
        }
    }
    while (ni > 0 && si < 47) { stats[si++] = num_buf[--ni]; }
    const char *suffix = "/254  |  Ctrl+S to save";
    int sf = 0;
    while (suffix[sf] && si < 47) { stats[si++] = suffix[sf++]; }
    stats[si] = '\0';
    np_draw_string(wx + 20, footer_y + 4, stats, 0x94A3B8, fb, pitch, wx, wy, ww, wh);

    int cx = wx + 18, cy = wy + 70;
    int clip_x1 = wx + 14;
    int clip_y1 = wy + 66;
    int clip_x2 = wx + ww - 22;
    int clip_y2 = footer_y - 8;

    for (int i = 0; i < np->len; i++) {
        char c = np->text[i];
        if (c == '\n') {
            cx = wx + 18;
            cy += 16;
        } else {
            if (cx >= clip_x2) {
                cx = wx + 18;
                cy += 16;
            }
            cx += vbe_draw_term_text(cx, cy, c, 0xE2E8F0, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
        }
    }
}
