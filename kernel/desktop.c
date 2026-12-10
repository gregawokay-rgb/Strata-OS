#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/terminal.h"

extern Window terminal_win;
extern Window taskmgr_win;
extern Window filemanager_win;
extern Window settings_win;
extern Window browser_win;
extern Window about_win;
extern int http_get_request(const char *host, const char *path, char *out_buf, int max_len);
extern int http_fetch_live_date_and_place(char *date_buf, int date_max, char *place_buf, int place_max);

extern unsigned char _binary_computer_raw_start[];
extern unsigned char _binary_recycle_raw_start[];
extern unsigned char _binary_settings_raw_start[];
extern unsigned char _binary_notepad_raw_start[];
extern unsigned char _binary_terminal_raw_start[];
extern unsigned char _binary_taskmgr_raw_start[];
extern unsigned char _binary_browser_raw_start[];

char global_weather_text[64] = "CANTERBURY  8 C  CLOUDY";
char global_live_date_text[64] = "DATE: SYNCING...";
char global_live_place_text[64] = "PLACE: SYNCING...";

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
} DesktopIcon;

static DesktopIcon icons[] = {
    { "MY COMPUTER", 40, 30, &filemanager_win, _binary_computer_raw_start },
    { "TASK MGR", 40, 140, &taskmgr_win, _binary_taskmgr_raw_start },
    { "SETTINGS", 40, 250, &settings_win, _binary_settings_raw_start },
    { "RECYCLE BIN", 40, 360, 0, _binary_recycle_raw_start },
    { "NOTEPAD", 40, 470, 0, _binary_notepad_raw_start },
    { "TERMINAL", 40, 580, &terminal_win, _binary_terminal_raw_start },
    { "BROWSER", 40, 690, &browser_win, _binary_browser_raw_start }
};
#define NUM_ICONS (sizeof(icons) / sizeof(icons[0]))

static int dragged_icon = -1;
static int icon_off_x = 0;
static int icon_off_y = 0;

static void desktop_draw_char(int cx, int cy, char c, unsigned int color, uint32_t *fb, uint32_t pitch) {
    if ((unsigned char)c == 248U) { 
        for (int dy = 1; dy <= 3; dy++) {
            for (int dx = 2; dx <= 4; dx++) {
                int px = cx + dx;
                int py = cy + dy;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    fb[py * pitch + px] = color;
                }
            }
        }
        return;
    }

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
        [':'] = {0x00, 0x24, 0x24, 0x00, 0x24, 0x24, 0x00, 0x00},
        [' '] = {0},
    };

    if (c >= 'a' && c <= 'z') c -= 32;
    if ((unsigned char)c >= 128) return;
    const unsigned char *glyph = font[(unsigned char)c];
    for (int row = 0; row < 8; row++) {
        unsigned char line = glyph[row];
        for (int col = 0; col < 8; col++) {
            if (line & (1 << (7 - col))) {
                int px = cx + col;
                int py = cy + row;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    fb[py * pitch + px] = color;
                }
            }
        }
    }
}

void desktop_draw_icons(void) {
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
                int k = 0; const char *p = "DATE: ";
                while (p[k] && k < 63) { global_live_date_text[k] = p[k]; k++; }
                int d = 0;
                while (f_date[d] && k < 63) { global_live_date_text[k++] = f_date[d++]; }
                global_live_date_text[k] = '\0';
            }
            if (f_place[0] != '\0') {
                int k = 0; const char *p = "PLACE: ";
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

        int len = 0;
        while (icons[i].name[len] != '\0') len++;
        int text_w = len * 8;
        int text_x = ix + 16 - (text_w / 2);

        int box_l = (ix < text_x ? ix : text_x) - 4;
        int box_r = ((ix + 32) > (text_x + text_w) ? (ix + 32) : (text_x + text_w)) + 4;
        int box_t = iy - 2;
        int box_b = iy + 46;

        int hovered = (mouse_x >= box_l && mouse_x <= box_r && mouse_y >= box_t && mouse_y <= box_b);
        if (hovered) {
            for (int y = box_t; y <= box_b; y++) {
                for (int x = box_l; x <= box_r; x++) {
                    if (x >= 0 && x < 1920 && y >= 0 && y < 1080) {
                        uint32_t *dest = fb + (y * pitch + x);
                        uint32_t r = (((*dest >> 16) & 0xFF) * 3 + 59) / 4;
                        uint32_t g = (((*dest >> 8) & 0xFF) * 3 + 130) / 4;
                        uint32_t b = ((*dest & 0xFF) * 3 + 246) / 4;
                        *dest = 0xFF000000 | (r << 16) | (g << 8) | b;
                    }
                }
            }
        }

        // Draw Icon Bitmap
        unsigned char *raw = icons[i].raw_data;
        for (int ry = 0; ry < 32; ry++) {
            for (int rx = 0; rx < 32; rx++) {
                int px = ix + rx;
                int py = iy + ry;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    uint32_t pixel = *((uint32_t*)(raw + (ry * 32 + rx) * 4));
                    uint32_t a = (pixel >> 24) & 0xFF;
                    if (a > 10) {
                        uint32_t r = (pixel >> 16) & 0xFF;
                        uint32_t g = (pixel >> 8) & 0xFF;
                        uint32_t b = pixel & 0xFF;

                        if (a == 255) {
                            fb[py * pitch + px] = 0xFF000000 | (r << 16) | (g << 8) | b;
                        } else {
                            uint32_t *dest = fb + (py * pitch + px);
                            uint32_t dr = (*dest >> 16) & 0xFF;
                            uint32_t dg = (*dest >> 8) & 0xFF;
                            uint32_t db = *dest & 0xFF;

                            uint32_t final_r = (r * a + dr * (255 - a)) / 255;
                            uint32_t final_g = (g * a + dg * (255 - a)) / 255;
                            uint32_t final_b = (b * a + db * (255 - a)) / 255;

                            *dest = 0xFF000000 | (final_r << 16) | (final_g << 8) | final_b;
                        }
                    }
                }
            }
        }

        // Draw Icon Text Label Below
        for (int c = 0; icons[i].name[c] != '\0'; c++) {
            desktop_draw_char(text_x + (c * 8), iy + 34, icons[i].name[c], 0xFFFFFF, fb, pitch);
        }
    }

    // --- BOTTOM-LEFT WEATHER WIDGET (Global Live Data) ---
    int wx = 30;
    int wy = 940;

    for (int y = wy; y < wy + 56; y++) {
        for (int x = wx; x < wx + 340; x++) {
            if (x >= 0 && x < 1920 && y >= 0 && y < 1080) {
                uint32_t *dest = fb + (y * pitch + x);
                uint32_t dr = (*dest >> 16) & 0xFF;
                uint32_t dg = (*dest >> 8) & 0xFF;
                uint32_t db = *dest & 0xFF;
                uint32_t r = (dr * 2 + 15) / 3;
                uint32_t g = (dg * 2 + 23) / 3;
                uint32_t b = (db * 2 + 42) / 3;
                *dest = 0xFF000000 | (r << 16) | (g << 8) | b;
            }
        }
    }

    int tx = wx + 14;
    int ty = wy + 8;
    for (int c = 0; global_weather_text[c] != '\0'; c++) {
        char ch = global_weather_text[c];
        if (ch == 'C' && c > 1 && global_weather_text[c-1] >= '0' && global_weather_text[c-1] <= '9' && global_weather_text[c-2] == ' ') {
            desktop_draw_char(tx, ty, 248, 0x38BDF8, fb, pitch);
            tx += 8;
            desktop_draw_char(tx, ty, 'C', 0xF8FAFC, fb, pitch);
        } else {
            desktop_draw_char(tx, ty, ch, 0xF8FAFC, fb, pitch);
        }
        tx += 8;
    }
    int dx = wx + 14, dy = wy + 22;
    for (int c = 0; global_live_date_text[c] != '\0'; c++) {
        desktop_draw_char(dx, dy, global_live_date_text[c], 0x93C5FD, fb, pitch);
        dx += 8;
    }
    int px = wx + 14, py = wy + 36;
    for (int c = 0; global_live_place_text[c] != '\0'; c++) {
        desktop_draw_char(px, py, global_live_place_text[c], 0x86EFAC, fb, pitch);
        px += 8;
    }
}

Window* desktop_update_dragging(int mouse_x, int mouse_y, int mouse_down) {
    static int prev_down = 0;
    Window *target_win = 0;

    if (mouse_down && !prev_down) {
        dragged_icon = -1;
        for (unsigned int i = 0; i < NUM_ICONS; i++) {
            int ix = icons[i].x;
            int iy = icons[i].y;
            int box_l = ix - 4;
            int box_r = ix + 36;
            int box_t = iy - 2;
            int box_b = iy + 46;

            if (mouse_x >= box_l && mouse_x <= box_r && mouse_y >= box_t && mouse_y <= box_b) {
                dragged_icon = i;
                icon_off_x = mouse_x - ix;
                icon_off_y = mouse_y - iy;
                target_win = icons[i].win;
                break;
            }
        }
    } else if (mouse_down && prev_down) {
        if (dragged_icon != -1) {
            icons[dragged_icon].x = mouse_x - icon_off_x;
            icons[dragged_icon].y = mouse_y - icon_off_y;
            if (icons[dragged_icon].x < 0) icons[dragged_icon].x = 0;
            if (icons[dragged_icon].x > 1880) icons[dragged_icon].x = 1880;
            if (icons[dragged_icon].y < 0) icons[dragged_icon].y = 0;
            if (icons[dragged_icon].y > 950) icons[dragged_icon].y = 950;
        }
    } else {
        dragged_icon = -1;
    }

    prev_down = mouse_down;
    return target_win;
}
