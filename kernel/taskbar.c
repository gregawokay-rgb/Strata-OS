#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/sound.h"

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
                    fb[py * pitch + px] = vbe_blend_pixel(pixel & 0x00FFFFFFU, fb[py * pitch + px], (uint8_t)a);
                }
            }
        }
    }
}

static void draw_soft_pill(int x0, int y0, int w, int h, uint32_t color, uint8_t alpha, uint32_t *fb, uint32_t pitch) {
    if (!fb || w <= 0 || h <= 0 || alpha == 0) return;
    int y_start = y0 < 0 ? 0 : y0;
    int y_end = y0 + h > 1080 ? 1080 : y0 + h;
    int x_start = x0 < 0 ? 0 : x0;
    int x_end = x0 + w > 1920 ? 1920 : x0 + w;

    for (int y = y_start; y < y_end; y++) {
        uint32_t *row = fb + (size_t)y * pitch;
        for (int x = x_start; x < x_end; x++) {
            uint8_t a = alpha;
            if ((x == x0 || x == x0 + w - 1) && (y == y0 || y == y0 + h - 1)) {
                a = (uint8_t)(((uint32_t)alpha * 70U) / 255U);
            }
            if (a == 255) {
                row[x] = 0xFF000000U | (color & 0x00FFFFFFU);
            } else if (a > 0) {
                row[x] = vbe_blend_pixel(color, row[x], a);
            }
        }
    }
}

void taskbar_draw(void) {
    uint32_t *fb = vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    /* Translucent frosted-glass top bar with subtle specular top edge and soft bottom border */
    for (int y = 0; y < 28; y++) {
        uint32_t row_col = (y == 0) ? 0x94A3B8U : ((y == 27) ? 0x475569U : 0x0F172AU);
        uint32_t alpha = (y == 0) ? 70U : ((y == 27) ? 110U : 168U);
        uint32_t inv = 255U - alpha;
        uint32_t fg_r = (row_col >> 16) & 0xFFU;
        uint32_t fg_g = (row_col >> 8) & 0xFFU;
        uint32_t fg_b = row_col & 0xFFU;
        uint32_t *row = fb + (size_t)y * pitch;

        for (int x = 0; x < 1920; x++) {
            uint32_t bg = row[x];
            uint32_t pr = fg_r * alpha + ((bg >> 16) & 0xFFU) * inv;
            uint32_t pg = fg_g * alpha + ((bg >> 8) & 0xFFU) * inv;
            uint32_t pb = fg_b * alpha + (bg & 0xFFU) * inv;
            uint32_t r = (pr + 1U + (pr >> 8)) >> 8;
            uint32_t g = (pg + 1U + (pg >> 8)) >> 8;
            uint32_t b = (pb + 1U + (pb >> 8)) >> 8;
            row[x] = 0xFF000000U | (r << 16) | (g << 8) | b;
        }
    }

    draw_soft_pill(8, 3, 56, 22, 0x38BDF8, 36, fb, pitch);
    vbe_draw_smooth_string(14, 5, "APPS", 1, 0x7DD3FC, fb, pitch, 0, 0, 120, 28);

    /* Thin, crisp Wi-Fi signal arcs over a small dot */
    int wx = 1666;
    int wy = 6;
    int wcx = wx + 9;
    int wcy = wy + 16;
    for (int dy = -13; dy <= -2; dy++) {
        for (int dx = -12; dx <= 12; dx++) {
            int adx = dx < 0 ? -dx : dx;
            if (adx > (-dy) + 1) continue; /* Keep within ~45-deg fan */
            int d2 = dx * dx + dy * dy;
            uint32_t col = 0xE2E8F0;
            uint8_t alpha = 0;
            if (d2 >= 148 && d2 <= 172) {
                alpha = 230;
            } else if (d2 >= 84 && d2 <= 104) {
                alpha = 235;
            } else if (d2 >= 30 && d2 <= 46) {
                col = 0x7DD3FC;
                alpha = 245;
            }
            if (alpha > 0) {
                int px = wcx + dx;
                int py = wcy + dy;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    fb[py * pitch + px] = vbe_blend_pixel(col, fb[py * pitch + px], alpha);
                }
            }
        }
    }
    draw_soft_pill(wcx - 1, wcy - 2, 3, 3, 0xF8FAFC, 255, fb, pitch);

    /* Windows-style speaker silhouette with curved sound arcs */
    int vx = 1708;
    int vy = 6;
    /* Speaker back block + angled cone */
    draw_soft_pill(vx + 1, vy + 6, 3, 5, 0xF8FAFC, 245, fb, pitch);
    for (int row = 0; row <= 10; row++) {
        int half_open = (row < 5) ? (4 - row) : (row - 5);
        int py = vy + 3 + row;
        int x_start = vx + 4;
        int x_end = vx + 8 - (half_open / 2);
        if (x_end >= x_start) {
            draw_soft_pill(x_start, py, x_end - x_start + 1, 1, 0xF8FAFC, 245, fb, pitch);
        }
    }
    /* Curved sound arcs or mute X to the right of the speaker */
    int scx = vx + 8;
    int scy = vy + 8;
    if (!sound_is_muted()) {
        for (int dy = -6; dy <= 6; dy++) {
            for (int dx = 1; dx <= 7; dx++) {
                int d2 = dx * dx + dy * dy;
                uint32_t col = 0xCBD5E1;
                uint8_t alpha = 0;
                if (d2 >= 11 && d2 <= 18 && dx <= 4) {
                    alpha = 225;
                } else if (d2 >= 28 && d2 <= 39 && dx <= 6) {
                    col = 0x7DD3FC;
                    alpha = 220;
                }
                if (alpha > 0) {
                    int px = scx + dx;
                    int py = scy + dy;
                    if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                        fb[py * pitch + px] = vbe_blend_pixel(col, fb[py * pitch + px], alpha);
                    }
                }
            }
        }
    } else {
        for (int k = -3; k <= 3; k++) {
            int x1 = scx + 4 + k;
            int y1 = scy + k;
            int y2 = scy - k;
            if (x1 >= 0 && x1 < 1920 && y1 >= 0 && y1 < 1080) {
                fb[y1 * pitch + x1] = vbe_blend_pixel(0xF87171, fb[y1 * pitch + x1], 245);
            }
            if (x1 >= 0 && x1 < 1920 && y2 >= 0 && y2 < 1080) {
                fb[y2 * pitch + x1] = vbe_blend_pixel(0xF87171, fb[y2 * pitch + x1], 245);
            }
        }
    }

    /* Sleek rounded battery indicator */
    int bat_x = 1748;
    int bat_y = 8;
    int bat_w = 24;
    int bat_h = 12;
    int charge_pct = 85;

    draw_soft_pill(bat_x + 1, bat_y, bat_w - 2, 1, 0xCBD5E1, 215, fb, pitch);
    draw_soft_pill(bat_x + 1, bat_y + bat_h - 1, bat_w - 2, 1, 0xCBD5E1, 215, fb, pitch);
    draw_soft_pill(bat_x, bat_y + 1, 1, bat_h - 2, 0xCBD5E1, 215, fb, pitch);
    draw_soft_pill(bat_x + bat_w - 1, bat_y + 1, 1, bat_h - 2, 0xCBD5E1, 215, fb, pitch);
    draw_soft_pill(bat_x + bat_w, bat_y + 4, 2, bat_h - 8, 0xCBD5E1, 200, fb, pitch);

    int fill_w = ((bat_w - 6) * charge_pct) / 100;
    if (fill_w < 2) fill_w = 2;
    draw_soft_pill(bat_x + 3, bat_y + 3, fill_w, bat_h - 6, 0x34D399, 245, fb, pitch);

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

    vbe_draw_smooth_string(1810, 5, time_str, 1, 0xF3F4F6, fb, pitch, 1800, 0, 1920, 28);

    Window *apps[] = { &terminal_win, &filemanager_win, &taskmgr_win, &settings_win, &browser_win };
    unsigned char *icons[] = {
        _binary_terminal_raw_start,
        _binary_computer_raw_start,
        _binary_taskmgr_raw_start,
        _binary_settings_raw_start,
        _binary_browser_raw_start
    };

    /* Translucent frosted-glass floating dock pill behind app icons */
    int dock_w = 328;
    int dock_h = 40;
    int dock_x = (1920 - dock_w) / 2; /* 796 */
    int dock_y = 1035;

    /* Soft outer shadow and glass capsule */
    draw_soft_pill(dock_x + 2, dock_y + 3, dock_w, dock_h, 0x020617, 110, fb, pitch);
    draw_soft_pill(dock_x, dock_y, dock_w, dock_h, 0x0F172A, 152, fb, pitch);
    /* Subtle top glass reflection rim */
    draw_soft_pill(dock_x + 12, dock_y, dock_w - 24, 1, 0xF8FAFC, 72, fb, pitch);

    int bx = dock_x + 12;
    for (int i = 0; i < 5; i++) {
        int is_open = apps[i]->visible && apps[i]->active;
        int iy = is_open ? (dock_y + 3) : (dock_y + 4);
        unsigned int tile_col = is_open ? 0x38BDF8 : 0x1E293B;
        uint8_t tile_alpha = is_open ? 68 : 135;

        draw_soft_pill(bx, iy, 48, 32, tile_col, tile_alpha, fb, pitch);
        draw_soft_pill(bx + 7, iy, 34, 1, 0xFFFFFF, is_open ? 95 : 36, fb, pitch);
        draw_icon_raw(icons[i], bx + 12, iy + 4, fb, pitch);

        if (apps[i]->active) {
            draw_soft_pill(bx + 15, dock_y + dock_h - 4, 18, 3, 0x7DD3FC, 230, fb, pitch);
        }
        bx += 62;
    }
}

void taskbar_handle_click(int mx, int my) {
    if (my >= 0 && my < 28) {
        if (mx >= 10 && mx <= 60) {
            sound_play_click();
            start_menu_toggle();
            return;
        }
        if (mx >= 1704 && mx <= 1728) {
            int now_muted = sound_toggle_mute();
            taskbar_draw();
            if (!now_muted) {
                sound_play_notify();
            }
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
