#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"

extern void start_menu_toggle(void);
extern Window terminal_win;
extern Window taskmgr_win;
extern Window filemanager_win;
extern Window settings_win;
extern Window browser_win;
extern void bring_to_front(int win_idx);
extern Window *window_list[];
extern int total_windows;

extern unsigned char _binary_terminal_raw_start[];
extern unsigned char _binary_computer_raw_start[];
extern unsigned char _binary_taskmgr_raw_start[];
extern unsigned char _binary_settings_raw_start[];
extern unsigned char _binary_browser_raw_start[];

static inline unsigned char cmos_read(unsigned char reg) {
    __asm__ __volatile__("outb %0, $0x70" : : "a"(reg));
    unsigned char res;
    __asm__ __volatile__("inb $0x71, %0" : "=a"(res));
    return res;
}

static unsigned char bcd_to_bin(unsigned char bcd) {
    return (bcd & 0x0F) + ((bcd >> 4) * 10);
}

static void tb_draw_char(int cx, int cy, char c, unsigned int color, uint32_t *fb, uint32_t pitch) {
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
    const unsigned char *glyph = font[(unsigned char)c];
    for (int row = 0; row < 8; row++) {
        unsigned char line = glyph[row];
        for (int col = 0; col < 8; col++) {
            if (line & (1 << (7 - col))) {
                int px = cx + col;
                int py = cy + row;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    ((uint32_t*)fb)[py * pitch + px] = color;
                }
            }
        }
    }
}

static void draw_icon_raw(unsigned char *raw, int dest_x, int dest_y, uint32_t *fb, uint32_t pitch) {
    if (!raw) return;
    for (int ry = 0; ry < 24; ry++) {
        for (int rx = 0; rx < 24; rx++) {
            int src_rx = (rx * 32) / 24;
            int src_ry = (ry * 32) / 24;
            uint32_t pixel = *((uint32_t*)(raw + (src_ry * 32 + src_rx) * 4));
            uint32_t a = (pixel >> 24) & 0xFF;
            if (a > 10) {
                int px = dest_x + rx;
                int py = dest_y + ry;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    uint32_t r = (pixel >> 16) & 0xFF;
                    uint32_t g = (pixel >> 8) & 0xFF;
                    uint32_t b = pixel & 0xFF;
                    fb[py * pitch + px] = 0xFF000000 | (r << 16) | (g << 8) | b;
                }
            }
        }
    }
}

void taskbar_draw(void) {
    uint32_t *fb = vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    // 1. Draw Top Panel (y: 0 to 28)
    for (int y = 0; y < 28; y++) {
        for (int x = 0; x < 1920; x++) {
            ((uint32_t*)fb)[y * pitch + x] = 0x111827;
        }
    }
    for (int x = 0; x < 1920; x++) {
        fb[27 * pitch + x] = 0x374151;
    }

    // "APPS" Menu Button on Top Left
    tb_draw_char(14, 10, 'A', 0x38BDF8, fb, pitch);
    tb_draw_char(22, 10, 'P', 0x38BDF8, fb, pitch);
    tb_draw_char(30, 10, 'P', 0x38BDF8, fb, pitch);
    tb_draw_char(38, 10, 'S', 0x38BDF8, fb, pitch);

    // --- REFINED SYSTEM TRAY ICONS (Top Right) ---

    // 1. Refined Wi-Fi Arc Icon (x: 1670)
    int wx = 1670;
    int wy = 12;
    // Outer arc line segment
    for (int x = wx; x <= wx + 12; x++) {
        fb[(wy + 2) * pitch + x] = 0xF3F4F6;
    }
    // Middle arc line segment
    for (int x = wx + 2; x <= wx + 10; x++) {
        fb[(wy + 5) * pitch + x] = 0xF3F4F6;
    }
    // Inner arc line segment
    for (int x = wx + 4; x <= wx + 8; x++) {
        fb[(wy + 8) * pitch + x] = 0xF3F4F6;
    }
    // Bottom signal dot
    fb[(wy + 10) * pitch + (wx + 6)] = 0xF3F4F6;

    // 2. Refined Speaker / Volume Icon (x: 1710)
    int vx = 1710;
    int vy = 12;
    // Speaker box block
    for (int y = vy + 3; y <= vy + 7; y++) {
        fb[y * pitch + (vx + 2)] = 0xF3F4F6;
        fb[y * pitch + (vx + 3)] = 0xF3F4F6;
        fb[y * pitch + (vx + 4)] = 0xF3F4F6;
    }
    // Speaker cone diagonals / flare
    fb[(vy + 2) * pitch + (vx + 5)] = 0xF3F4F6;
    fb[(vy + 3) * pitch + (vx + 5)] = 0xF3F4F6;
    fb[(vy + 7) * pitch + (vx + 5)] = 0xF3F4F6;
    fb[(vy + 8) * pitch + (vx + 5)] = 0xF3F4F6;
    // Sound wave arc outside speaker
    fb[(vy + 3) * pitch + (vx + 8)] = 0xF3F4F6;
    fb[(vy + 4) * pitch + (vx + 9)] = 0xF3F4F6;
    fb[(vy + 5) * pitch + (vx + 9)] = 0xF3F4F6;
    fb[(vy + 6) * pitch + (vx + 9)] = 0xF3F4F6;
    fb[(vy + 7) * pitch + (vx + 8)] = 0xF3F4F6;

    // 3. Proportional Battery Icon (x: 1750)
    int bat_x = 1750;
    int bat_y = 11;
    int bat_w = 22;
    int bat_h = 10;
    int charge_pct = 85;

    for (int y = bat_y; y < bat_y + bat_h; y++) {
        for (int x = bat_x; x < bat_x + bat_w; x++) {
            if (y == bat_y || y == bat_y + bat_h - 1 || x == bat_x || x == bat_x + bat_w - 1) {
                fb[y * pitch + x] = 0x9CA3AF;
            }
        }
    }
    for (int y = bat_y + 3; y < bat_y + bat_h - 3; y++) {
        fb[y * pitch + (bat_x + bat_w)] = 0x9CA3AF;
        fb[y * pitch + (bat_x + bat_w + 1)] = 0x9CA3AF;
    }
    int fill_w = ((bat_w - 4) * charge_pct) / 100;
    for (int y = bat_y + 2; y < bat_y + bat_h - 2; y++) {
        for (int x = bat_x + 2; x < bat_x + 2 + fill_w; x++) {
            fb[y * pitch + x] = 0x10B981;
        }
    }

    // Top Panel Clock
    unsigned char rtc_h = bcd_to_bin(cmos_read(0x04));
    unsigned char rtc_m = bcd_to_bin(cmos_read(0x02));
    unsigned char rtc_s = bcd_to_bin(cmos_read(0x00));

    char time_str[9];
    time_str[0] = '0' + (rtc_h / 10);
    time_str[1] = '0' + (rtc_h % 10);
    time_str[2] = ':';
    time_str[3] = '0' + (rtc_m / 10);
    time_str[4] = '0' + (rtc_m % 10);
    time_str[5] = ':';
    time_str[6] = '0' + (rtc_s / 10);
    time_str[7] = '0' + (rtc_s % 10);
    time_str[8] = '\0';

    int top_clock_x = 1810;
    for (int i = 0; time_str[i] != '\0'; i++) {
        tb_draw_char(top_clock_x, 10, time_str[i], 0xF3F4F6, fb, pitch);
        top_clock_x += 8;
    }

    // 2. Draw Bottom Icon-Only Dock (y: 1036 to 1080)
    for (int y = 1036; y < 1080; y++) {
        for (int x = 0; x < 1920; x++) {
            ((uint32_t*)fb)[y * pitch + x] = 0x0F172A;
        }
    }
    for (int x = 0; x < 1920; x++) {
        ((uint32_t*)fb)[1036 * pitch + x] = 0x1E293B;
    }

    Window *apps[] = { &terminal_win, &filemanager_win, &taskmgr_win, &settings_win, &browser_win };
    unsigned char *icons[] = { 
        _binary_terminal_raw_start, 
        _binary_computer_raw_start, 
        _binary_taskmgr_raw_start, 
        _binary_settings_raw_start, 
        _binary_browser_raw_start 
    };

    int bx = 780;
    for (int i = 0; i < 5; i++) {
        unsigned int btn_color = apps[i]->visible && apps[i]->active ? 0x334155 : 0x1E293B;
        for (int y = 1042; y < 1074; y++) {
            for (int x = bx; x < bx + 48; x++) {
                unsigned int col = (y == 1042 && apps[i]->active) ? 0x0EA5E9 : btn_color;
                ((uint32_t*)fb)[y * pitch + x] = col;
            }
        }
        draw_icon_raw(icons[i], bx + 12, 1046, fb, pitch);
        bx += 60;
    }
}

void taskbar_handle_click(int mx, int my) {
    if (my >= 0 && my < 28) {
        if (mx >= 10 && mx <= 60) {
            start_menu_toggle();
            return;
        }
    }

    if (my >= 1042 && my < 1074) {
        Window *apps[] = { &terminal_win, &filemanager_win, &taskmgr_win, &settings_win, &browser_win };
        int bx = 780;
        for (int i = 0; i < 5; i++) {
            if (mx >= bx && mx < bx + 48) {
                apps[i]->visible = 1;
                apps[i]->minimized = 0;
                for (int w = 0; w < total_windows; w++) {
                    if (window_list[w] == apps[i]) {
                        bring_to_front(w);
                        break;
                    }
                }
                break;
            }
            bx += 60;
        }
    }
}
