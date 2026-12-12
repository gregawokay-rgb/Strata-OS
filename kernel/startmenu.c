#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/session.h"

extern void shutdown_dialog_open(void);
extern void bring_to_front(int win_idx);
extern void register_window(Window *win);
extern Window *notepad_spawn(const char *filename, const char *content);
extern Window terminal_win;
extern Window taskmgr_win;
extern Window about_win;
extern Window *window_list[];
extern int total_windows;

static int menu_open = 0;
static const int MENU_X = 6;
static const int MENU_Y = 30;
static const int MENU_W = 220;
static const int MENU_H = 280;

static void open_menu_window(Window *win) {
    if (!win) return;
    int idx = -1;
    for (int i = 0; i < total_windows; i++) {
        if (window_list[i] == win) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        register_window(win);
        idx = total_windows - 1;
    }
    win->minimized = 0;
    win->visible = 1;
    if (idx >= 0) {
        bring_to_front(idx);
    }
}

void start_menu_toggle(void) {
    menu_open = !menu_open;
}

int start_menu_is_open(void) {
    return menu_open;
}

void start_menu_close(void) {
    menu_open = 0;
}

static void draw_menu_text(int start_x, int start_y, const char *str, uint32_t *fb, uint32_t pitch) {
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
        ['W'] = {0x41, 0x41, 0x41, 0x49, 0x55, 0x63, 0x41, 0x00},
        ['Y'] = {0x42, 0x42, 0x24, 0x18, 0x18, 0x18, 0x18, 0x00},
        [' '] = {0},
    };

    int cx = start_x;
    int cy = start_y;
    for (int i = 0; str[i] != '\0'; i++) {
        char c = str[i];
        if (c == '\n') {
            cx = start_x;
            cy += 12;
            continue;
        }
        if (c >= 'a' && c <= 'z') c -= 32;
        if ((unsigned char)c >= 128) continue;
        for (int row = 0; row < 8; row++) {
            unsigned char line = font[(unsigned char)c][row];
            for (int col = 0; col < 8; col++) {
                if (line & (1 << (7 - col))) {
                    int px = cx + col;
                    int py = cy + row;
                    if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                        fb[py * pitch + px] = 0x000000;
                    }
                }
            }
        }
        cx += 8;
    }
}

void start_menu_draw(void) {
    if (!menu_open) return;

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int mx = MENU_X;
    int my = MENU_Y;
    int mw = MENU_W;
    int mh = MENU_H;

    for (int y = my; y < my + mh; y++) {
        if (y < 0 || y >= 1080) continue;
        uint32_t *row = fb + (size_t)y * pitch;
        for (int x = mx; x < mx + mw; x++) {
            if (x >= 0 && x < 1920) row[x] = 0xC0C0C0;
        }
        if (y >= my + 2 && y < my + mh - 2) {
            for (int x = mx + 2; x < mx + 26; x++) {
                if (x >= 0 && x < 1920) row[x] = 0x800000;
            }
        }
    }
    for (int x = mx; x < mx + mw; x++) {
        if (x < 0 || x >= 1920) continue;
        if (my >= 0 && my < 1080) fb[(size_t)my * pitch + x] = 0xFFFFFF;
        if (my + mh - 1 >= 0 && my + mh - 1 < 1080) fb[(size_t)(my + mh - 1) * pitch + x] = 0x404040;
    }
    for (int y = my; y < my + mh; y++) {
        if (y < 0 || y >= 1080) continue;
        if (mx >= 0 && mx < 1920) fb[(size_t)y * pitch + mx] = 0xFFFFFF;
        if (mx + mw - 1 >= 0 && mx + mw - 1 < 1920) fb[(size_t)y * pitch + (mx + mw - 1)] = 0x404040;
    }
    draw_menu_text(mx + 7, my + 120, "S\nT\nR\nA\nT\nA", fb, pitch);

    int start_y = my + 14;
    int spacing = 52;

    draw_menu_text(mx + 56, start_y + 10, "TERMINAL", fb, pitch);
    for (int y = start_y + 6; y < start_y + 26; y++) {
        for (int x = mx + 30; x < mx + 50; x++) {
            int is_border = (y == start_y + 6 || y == start_y + 25 || x == mx + 30 || x == mx + 49);
            int is_prompt = (!is_border && ((x >= mx + 34 && x <= mx + 38 && y >= start_y + 12 && y <= start_y + 20) ||
                                            (x >= mx + 40 && x <= mx + 46 && y >= start_y + 18 && y <= start_y + 20)));
            fb[y * pitch + x] = is_border ? 0x000000 : (is_prompt ? 0x00FF00 : 0x000000);
        }
    }

    draw_menu_text(mx + 56, start_y + spacing + 10, "TASK MANAGER", fb, pitch);
    for (int y = start_y + spacing + 6; y < start_y + spacing + 26; y++) {
        for (int x = mx + 30; x < mx + 50; x++) {
            int is_border = (y == start_y + spacing + 6 || y == start_y + spacing + 25 || x == mx + 30 || x == mx + 49);
            int rx = x - (mx + 30);
            int ry = y - (start_y + spacing + 6);
            int is_ecg = (rx >= 2 && rx <= 5 && ry == 10) ||
                         (rx == 6 && ry == 9) ||
                         (rx == 7 && ry >= 4 && ry <= 8) ||
                         (rx == 8 && ry >= 9 && ry <= 15) ||
                         (rx == 9 && ry >= 10 && ry <= 12) ||
                         (rx >= 10 && rx <= 17 && ry == 10);
            fb[y * pitch + x] = is_border ? 0x000000 : (is_ecg ? 0x00FF00 : 0x000000);
        }
    }

    draw_menu_text(mx + 56, start_y + (spacing * 2) + 10, "NOTEPAD", fb, pitch);
    for (int y = start_y + (spacing * 2) + 6; y < start_y + (spacing * 2) + 26; y++) {
        for (int x = mx + 30; x < mx + 50; x++) {
            int is_border = (y == start_y + (spacing * 2) + 6 || y == start_y + (spacing * 2) + 25 || x == mx + 30 || x == mx + 49);
            int is_line = (!is_border && (y == start_y + (spacing * 2) + 10 || y == start_y + (spacing * 2) + 14 || y == start_y + (spacing * 2) + 18) && x >= mx + 34 && x <= mx + 45);
            fb[y * pitch + x] = is_border ? 0x000000 : (is_line ? 0x000000 : 0xFFFFFF);
        }
    }

    draw_menu_text(mx + 56, start_y + (spacing * 3) + 10, "ABOUT STRATA", fb, pitch);
    for (int y = start_y + (spacing * 3) + 6; y < start_y + (spacing * 3) + 26; y++) {
        for (int x = mx + 30; x < mx + 50; x++) {
            int is_border = (y == start_y + (spacing * 3) + 6 || y == start_y + (spacing * 3) + 25 || x == mx + 30 || x == mx + 49);
            fb[y * pitch + x] = is_border ? 0x000000 : 0x008080;
        }
    }

    int sd_y = start_y + (spacing * 4);
    draw_menu_text(mx + 56, sd_y + 10, "SHUT DOWN", fb, pitch);
    for (int y = sd_y + 6; y < sd_y + 26; y++) {
        for (int x = mx + 30; x < mx + 50; x++) {
            int is_border = (y == sd_y + 6 || y == sd_y + 25 || x == mx + 30 || x == mx + 49);
            int dx = x - (mx + 40);
            int dy = y - (sd_y + 16);
            int is_stem = (x >= mx + 39 && x <= mx + 40 && y >= sd_y + 9 && y <= sd_y + 15);
            int r2 = dx * dx + dy * dy;
            int is_ring = (!is_stem && r2 >= 25 && r2 <= 49 && !(dy < -1 && dx >= -2 && dx <= 2));
            fb[y * pitch + x] = is_border ? 0x000000 : ((is_stem || is_ring) ? 0xFFFFFF : 0xFF4040);
        }
    }
}

void start_menu_handle_click(int mx, int my) {
    if (!menu_open) return;
    if (mx >= MENU_X && mx <= MENU_X + MENU_W && my >= MENU_Y && my <= MENU_Y + MENU_H) {
        int rel_y = my - MENU_Y;
        if (rel_y >= 10 && rel_y < 60) {
            open_menu_window(&terminal_win);
        } else if (rel_y >= 60 && rel_y < 110) {
            open_menu_window(&taskmgr_win);
        } else if (rel_y >= 110 && rel_y < 160) {
            Window *np = notepad_spawn("UNTITLED.TXT", "");
            open_menu_window(np);
        } else if (rel_y >= 160 && rel_y < 210) {
            open_menu_window(&about_win);
        } else if (rel_y >= 210 && rel_y < 265) {
            if (session_has_role(STRATA_ROLE_ROOT)) {
                shutdown_dialog_open();
            } else {
                session_deny("System shutdown requires root");
            }
        }
    }
}
