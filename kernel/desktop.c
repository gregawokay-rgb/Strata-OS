#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/terminal.h"
static void dt_fill_glass_pill(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, int r,
                               uint32_t col, uint8_t alpha, int min_x, int min_y, int max_x, int max_y) {
    if (!fb || w <= 0 || h <= 0 || alpha == 0) return;
    if (r < 0) r = 0;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;

    int y_lo = min_y > 0 ? min_y : 0;
    int y_hi = max_y < 1079 ? max_y : 1079;
    int x_lo = min_x > 0 ? min_x : 0;
    int x_hi = max_x < 1919 ? max_x : 1919;

    int dy_start = y_lo - y0;
    int dy_end = y_hi - y0 + 1;
    if (dy_start < 0) dy_start = 0;
    if (dy_end > h) dy_end = h;

    int dx_start = x_lo - x0;
    int dx_end = x_hi - x0 + 1;
    if (dx_start < 0) dx_start = 0;
    if (dx_end > w) dx_end = w;
    if (dy_start >= dy_end || dx_start >= dx_end) return;

    int r2 = r * r;
    int r2_soft = (r2 * 7) / 10;
    uint8_t alpha_soft = (uint8_t)(((uint32_t)alpha * 65U) / 100U);

    for (int dy = dy_start; dy < dy_end; dy++) {
        int py = y0 + dy;
        uint32_t *row = fb + (size_t)py * pitch;
        int cy = 0;
        if (dy < r) cy = r - dy;
        else if (dy >= h - r) cy = dy - (h - 1 - r);
        int cy2 = cy * cy;

        for (int dx = dx_start; dx < dx_end; dx++) {
            int px = x0 + dx;
            int cx = 0;
            if (dx < r) cx = r - dx;
            else if (dx >= w - r) cx = dx - (w - 1 - r);

            uint8_t a = alpha;
            if (cx > 0 && cy > 0) {
                int dist2 = cx * cx + cy2;
                if (dist2 > r2) continue;
                if (dist2 > r2_soft) a = alpha_soft;
            }
            row[px] = vbe_blend_pixel(col, row[px], a);
        }
    }
}


extern Window terminal_win;
extern Window taskmgr_win;
extern Window filemanager_win;
extern Window settings_win;
extern Window browser_win;
extern Window about_win;
extern Window* notepad_spawn(const char *filename, const char *content);
extern void bring_to_front_ptr(Window *target);
extern int http_get_request(const char *host, const char *path, char *out_buf, int max_len);
extern int http_fetch_live_date_and_place(char *date_buf, int date_max, char *place_buf, int place_max);

extern unsigned char _binary_computer_raw_start[];
extern unsigned char _binary_recycle_raw_start[];
extern unsigned char _binary_settings_raw_start[];
extern unsigned char _binary_notepad_raw_start[];
extern unsigned char _binary_terminal_raw_start[];
extern unsigned char _binary_taskmgr_raw_start[];
extern unsigned char _binary_browser_raw_start[];

char global_weather_text[64] = "Canterbury  8 C  Cloudy";
char global_live_date_text[64] = "Date: Syncing...";
char global_live_place_text[64] = "Place: Syncing...";

void query_weather_for_country(const char *location_query) {
    char path[64];
    int p = 0;
    path[p++] = '/';

    for (int i = 0; location_query[i] != '\0' && p < 45; i++) {
        if (location_query[i] == ' ') {
            path[p++] = '+';
        } else {
            path[p++] = location_query[i];
        }
    }

    const char *format_suffix = "?format=3";
    for (int i = 0; format_suffix[i] != '\0'; i++) {
        path[p++] = format_suffix[i];
    }
    path[p] = '\0';

    char raw_response[256];
    int bytes = http_get_request("wttr.in", path, raw_response, sizeof(raw_response));
    if (bytes > 0) {
        int i = 0;
        while (raw_response[i] != '\0' && i < 63) {
            global_weather_text[i] = raw_response[i];
            i++;
        }
        global_weather_text[i] = '\0';
    }
}

typedef struct {
    const char *name;
    int x, y;
    Window *win;
    unsigned char *raw_data;
    int is_notepad;
    const char *elf_path;
} DesktopIcon;

extern int elf_run_executable(const char *filename);

static DesktopIcon icons[] = {
    { "My Computer", 44, 38,  &filemanager_win, _binary_computer_raw_start, 0, 0 },
    { "Task Mgr",    44, 148, &taskmgr_win,     _binary_taskmgr_raw_start,  0, 0 },
    { "Settings",    44, 258, &settings_win,    _binary_settings_raw_start, 0, 0 },
    { "Recycle",     44, 368, 0,                _binary_recycle_raw_start,  0, 0 },
    { "Notepad",     44, 478, 0,                _binary_notepad_raw_start,  1, 0 },
    { "Terminal",    44, 588, &terminal_win,    _binary_terminal_raw_start, 0, 0 },
    { "Browser",     44, 698, &browser_win,     _binary_browser_raw_start,  0, 0 }
};
#define NUM_ICONS (sizeof(icons) / sizeof(icons[0]))

static int dragged_icon = -1;
static int icon_off_x = 0;
static int icon_off_y = 0;
static int last_clicked_icon = -1;
static unsigned int last_icon_click_tick = 0;
static unsigned int desktop_tick = 0;

static void icon_bounds(const DesktopIcon *ic, int *out_l, int *out_t, int *out_r, int *out_b, int *out_text_x) {
    int ix = ic->x;
    int iy = ic->y;
    static int cached_w[16];
    static int cached_init = 0;
    int idx = (int)(ic - icons);
    int text_w = 0;
    if (idx >= 0 && idx < 16) {
        if (!cached_init) {
            for (unsigned int k = 0; k < NUM_ICONS && k < 16; k++) {
                cached_w[k] = vbe_measure_smooth_string(icons[k].name, 1);
            }
            cached_init = 1;
        }
        text_w = cached_w[idx];
    } else {
        text_w = vbe_measure_smooth_string(ic->name, 1);
    }
    int center_x = ix + 16;
    int text_x = center_x - (text_w / 2);
    if (text_x < 10) text_x = 10;

    int half_span = (text_w + 16) / 2;
    if (half_span < 22) half_span = 22;
    int l = center_x - half_span;
    int r = center_x + half_span;
    if (l < 6) {
        r += (6 - l);
        l = 6;
    }
    int t = iy - 4;
    int b = iy + 53;

    if (out_l) *out_l = l;
    if (out_t) *out_t = t;
    if (out_r) *out_r = r;
    if (out_b) *out_b = b;
    if (out_text_x) *out_text_x = text_x;
}

static Window* launch_icon_window(DesktopIcon *ic) {
    if (!ic) return 0;
    if (ic->elf_path && ic->elf_path[0] != '\0') {
        if (elf_run_executable(ic->elf_path) == 0) {
            return ic->win;
        }
    }
    if (ic->is_notepad) {
        Window *nw = notepad_spawn("notes.txt", "Strata os notepad\n");
        if (nw) {
            nw->visible = 1;
            nw->minimized = 0;
            bring_to_front_ptr(nw);
        }
        return nw;
    }
    if (ic->win) {
        ic->win->visible = 1;
        ic->win->minimized = 0;
        bring_to_front_ptr(ic->win);
    }
    return ic->win;
}

void desktop_draw_icons(void) {
    desktop_tick++;
    static int initialized = 0;
    if (!initialized) {
        initialized = 1;
        terminal_print("[Desktop] Triggering initial live weather query...\n");
        char f_date[64], f_place[64];
        char weather_loc[48];
        const char *fallback_loc = "Canterbury";
        int w_i = 0;
        while (fallback_loc[w_i] != '\0' && w_i < (int)sizeof(weather_loc) - 1) {
            weather_loc[w_i] = fallback_loc[w_i];
            w_i++;
        }
        weather_loc[w_i] = '\0';

        if (http_fetch_live_date_and_place(f_date, 64, f_place, 64) == 0) {
            if (f_place[0] != '\0') {
                int c_i = 0;
                while (f_place[c_i] != '\0' && f_place[c_i] != ',' && c_i < (int)sizeof(weather_loc) - 1) {
                    weather_loc[c_i] = f_place[c_i];
                    c_i++;
                }
                if (c_i > 0) weather_loc[c_i] = '\0';
            }
        }
        query_weather_for_country(weather_loc);
        if (f_date[0] != '\0' || f_place[0] != '\0') {
            if (f_date[0] != '\0') {
                int bad = 0;
                for (int i = 0; f_date[i] != '\0'; i++) {
                    if ((f_date[i]=='R' && f_date[i+1]=='e' && f_date[i+2]=='d' && f_date[i+3]=='i') ||
                        (f_date[i]=='T' && f_date[i+1]=='L' && f_date[i+2]=='S') ||
                        (f_date[i]=='H' && f_date[i+1]=='T' && f_date[i+2]=='T' && f_date[i+3]=='P') ||
                        (f_date[i]=='h' && f_date[i+1]=='t' && f_date[i+2]=='t' && f_date[i+3]=='p')) {
                        bad = 1;
                        break;
                    }
                }
                const char *val = bad ? "Unavailable" : f_date;
                int k = 0; const char *p = "Date: ";
                while (p[k] && k < 63) { global_live_date_text[k] = p[k]; k++; }
                int d = 0;
                while (val[d] && k < 63) { global_live_date_text[k++] = val[d++]; }
                global_live_date_text[k] = '\0';
            }
            if (f_place[0] != '\0') {
                int k = 0; const char *p = "Place: ";
                while (p[k] && k < 63) { global_live_place_text[k] = p[k]; k++; }
                int j = 0;
                while (f_place[j] && k < 63) { global_live_place_text[k++] = f_place[j++]; }
                global_live_place_text[k] = '\0';
            }
        }
    }

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    extern int mouse_x, mouse_y;

    for (unsigned int i = 0; i < NUM_ICONS; i++) {
        int ix = icons[i].x;
        int iy = icons[i].y;
        int box_l, box_t, box_r, box_b, text_x;
        icon_bounds(&icons[i], &box_l, &box_t, &box_r, &box_b, &text_x);

        int hovered = (mouse_x >= box_l && mouse_x <= box_r && mouse_y >= box_t && mouse_y <= box_b);

        const uint32_t *raw32 = (const uint32_t *)icons[i].raw_data;
        if (raw32) {
            int ry_start = iy < 0 ? -iy : 0;
            int ry_end = iy + 32 > 1080 ? 1080 - iy : 32;
            int rx_start = ix < 0 ? -ix : 0;
            int rx_end = ix + 32 > 1920 ? 1920 - ix : 32;

            for (int ry = ry_start; ry < ry_end; ry++) {
                uint32_t *dest_row = fb + (size_t)(iy + ry) * pitch + ix;
                const uint32_t *src_row = raw32 + (size_t)ry * 32;
                for (int rx = rx_start; rx < rx_end; rx++) {
                    uint32_t pixel = src_row[rx];
                    uint32_t a = (pixel >> 24) & 0xFFU;
                    if (a >= 250U) {
                        dest_row[rx] = 0xFF000000U | (pixel & 0x00FFFFFFU);
                    } else if (a > 10U) {
                        uint32_t *dest = &dest_row[rx];
                        *dest = vbe_blend_pixel(pixel & 0x00FFFFFFU, *dest, (uint8_t)a);
                    }
                }
            }
        }

        int center_x = ix + 16;
        int label_w = vbe_measure_smooth_string(icons[i].name, 1);
        int draw_text_x = center_x - (label_w / 2);
        if (draw_text_x < 6) draw_text_x = 6;
        vbe_draw_smooth_string(draw_text_x, iy + 34, icons[i].name, 1, hovered ? 0x7DD3FC : 0xF8FAFC, fb, pitch, 0, 28, 1920, 1036);
    }

    int wx = 28;
    int wy = 922;

    int w_x0 = wx < 0 ? 0 : wx;
    int w_x1 = wx + 500 > 1920 ? 1920 : wx + 500;
    int w_y0 = wy < 0 ? 0 : wy;
    int w_y1 = wy + 76 > 1080 ? 1080 : wy + 76;
    const uint32_t w_alpha = 176U;
    const uint32_t w_inv = 255U - w_alpha;
    const uint32_t w_r_fg = 0x0FU * w_alpha;
    const uint32_t w_g_fg = 0x17U * w_alpha;
    const uint32_t w_b_fg = 0x2AU * w_alpha;
    for (int y = w_y0; y < w_y1; y++) {
        uint32_t *row = fb + (size_t)y * pitch;
        for (int x = w_x0; x < w_x1; x++) {
            uint32_t bg = row[x];
            uint32_t pr = w_r_fg + ((bg >> 16) & 0xFFU) * w_inv;
            uint32_t pg = w_g_fg + ((bg >> 8) & 0xFFU) * w_inv;
            uint32_t pb = w_b_fg + (bg & 0xFFU) * w_inv;
            uint32_t r = (pr + 1U + (pr >> 8)) >> 8;
            uint32_t g = (pg + 1U + (pg >> 8)) >> 8;
            uint32_t b = (pb + 1U + (pb >> 8)) >> 8;
            row[x] = 0xFF000000U | (r << 16) | (g << 8) | b;
        }
    }
    dt_fill_glass_pill(fb, pitch, wx + 8, wy + 1, 240, 2, 1, 0x60A5FA, 190, 0, 28, 1919, 1035);
    dt_fill_glass_pill(fb, pitch, wx + 254, wy + 1, 236, 2, 1, 0xA855F7, 165, 0, 28, 1919, 1035);

    vbe_draw_smooth_string(wx + 14, wy + 5, global_weather_text, 1, 0xF8FAFC, fb, pitch, wx + 4, wy + 2, wx + 492, wy + 70);
    vbe_draw_smooth_string(wx + 14, wy + 24, global_live_date_text, 1, 0x93C5FD, fb, pitch, wx + 4, wy + 2, wx + 492, wy + 70);
    vbe_draw_smooth_string(wx + 14, wy + 43, global_live_place_text, 1, 0x86EFAC, fb, pitch, wx + 4, wy + 2, wx + 492, wy + 70);
}

Window* desktop_update_dragging(int mouse_x, int mouse_y, int mouse_down) {
    static int prev_down = 0;
    Window *target_win = 0;

    if (mouse_down && !prev_down) {
        dragged_icon = -1;
        for (unsigned int i = 0; i < NUM_ICONS; i++) {
            int box_l, box_t, box_r, box_b;
            icon_bounds(&icons[i], &box_l, &box_t, &box_r, &box_b, 0);

            if (mouse_x >= box_l && mouse_x <= box_r && mouse_y >= box_t && mouse_y <= box_b) {
                dragged_icon = (int)i;
                icon_off_x = mouse_x - icons[i].x;
                icon_off_y = mouse_y - icons[i].y;

                if (last_clicked_icon != (int)i || (desktop_tick - last_icon_click_tick) >= 15) {
                    target_win = launch_icon_window(&icons[i]);
                    last_clicked_icon = (int)i;
                    last_icon_click_tick = desktop_tick;
                } else {
                    target_win = icons[i].win;
                }
                break;
            }
        }
    } else if (mouse_down && prev_down) {
        if (dragged_icon != -1) {
            icons[dragged_icon].x = mouse_x - icon_off_x;
            icons[dragged_icon].y = mouse_y - icon_off_y;
            if (icons[dragged_icon].x < 8) icons[dragged_icon].x = 8;
            if (icons[dragged_icon].x > 1880) icons[dragged_icon].x = 1880;
            if (icons[dragged_icon].y < 28) icons[dragged_icon].y = 28;
            if (icons[dragged_icon].y > 950) icons[dragged_icon].y = 950;
        }
    } else {
        dragged_icon = -1;
    }

    prev_down = mouse_down;
    return target_win;
}
