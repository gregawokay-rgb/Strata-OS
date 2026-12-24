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

extern int sound_is_muted(void);
extern int sound_toggle_mute(void);
extern void sound_play_click(void);
extern void sound_beep(uint32_t freq_hz, uint32_t duration_ms);

static int menu_open = 0;
static int active_rail_tab = 0;

/* Quick-toggle states */
static int tog_mute = 0;
static int tog_accent = 1;
static int tog_compact = 0;
static int tog_night_tint = 0;
static int tog_hints = 1;
static int tog_power_save = 0;

/* Hover tracking (-1 = none) */
static int hover_rail = -1;
static int hover_app = -1;
static int hover_tile = -1;

static const int MENU_X = 24;
static const int MENU_Y = 48;
static const int MENU_W = 588;
static const int MENU_H = 404;

static uint8_t cmos_read_sm(unsigned char reg) {
    uint8_t val = 0;
    __asm__ volatile ("outb %1, %0" : : "Nd"((uint16_t)0x70), "a"(reg));
    __asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"((uint16_t)0x71));
    return val;
}

static unsigned char bcd2bin_sm(unsigned char bcd) {
    return (unsigned char)(((bcd >> 4) * 10) + (bcd & 0x0F));
}

static int isqrt_sm(int v) {
    if (v <= 0) return 0;
    int res = 0;
    int bit = 1 << 14;
    while (bit > v) bit >>= 2;
    while (bit != 0) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

static uint32_t blend_sm(uint32_t fg, uint32_t bg, uint8_t alpha) {
    if (alpha == 0) return bg;
    if (alpha >= 255) return 0xFF000000U | (fg & 0x00FFFFFFU);
    uint32_t inv = 255U - alpha;
    uint32_t r = (((fg >> 16) & 0xFFU) * alpha + ((bg >> 16) & 0xFFU) * inv + 128U) >> 8;
    uint32_t g = (((fg >> 8) & 0xFFU) * alpha + ((bg >> 8) & 0xFFU) * inv + 128U) >> 8;
    uint32_t b = ((fg & 0xFFU) * alpha + (bg & 0xFFU) * inv + 128U) >> 8;
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

static void draw_rounded_card(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, int rad,
                              uint32_t fill_col, uint8_t fill_alpha,
                              uint32_t border_col, uint8_t border_alpha) {
    if (!fb || w <= 2 || h <= 2) return;
    int max_r = (w < h ? w : h) / 2;
    if (rad < 0) rad = 0;
    if (rad > max_r) rad = max_r;

    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > 1920 ? 1920 : x + w;
    int y1 = y + h > 1080 ? 1080 : y + h;
    if (x0 >= x1 || y0 >= y1) return;

    int inner_l = x + rad;
    int inner_r = x + w - 1 - rad;
    int inner_t = y + rad;
    int inner_b = y + h - 1 - rad;

    int span_x0 = inner_l > x0 ? inner_l : x0;
    int span_x1 = (inner_r + 1) < x1 ? (inner_r + 1) : x1;
    int max_d = rad + 1;
    int max_d2 = max_d * max_d;
    uint32_t solid_fill = 0xFF000000U | (fill_col & 0x00FFFFFFU);

    for (int py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * pitch;
        int row_in_y = (py >= inner_t && py <= inner_b);

        if (row_in_y && fill_alpha > 0 && span_x0 < span_x1) {
            if (fill_alpha >= 255) {
                for (int px = span_x0; px < span_x1; px++) {
                    row[px] = solid_fill;
                }
            } else {
                for (int px = span_x0; px < span_x1; px++) {
                    row[px] = blend_sm(fill_col, row[px], fill_alpha);
                }
            }
        }

        for (int px = x0; px < x1; px++) {
            if (row_in_y && px >= inner_l && px <= inner_r) {
                continue;
            }

            int cx = px;
            int cy = py;
            if (px < inner_l) cx = inner_l;
            else if (px > inner_r) cx = inner_r;
            if (py < inner_t) cy = inner_t;
            else if (py > inner_b) cy = inner_b;

            int dx = px - cx;
            int dy = py - cy;
            int d2 = dx * dx + dy * dy;
            if (d2 > max_d2) continue;

            int dist = isqrt_sm(d2);
            if (dist > max_d) continue;

            if (rad > 0 && dist >= rad - 1) {
                int edge_dist = dist - (rad - 1);
                uint8_t ba = border_alpha;
                if (edge_dist > 1) {
                    int fall = 3 - edge_dist;
                    if (fall < 0) fall = 0;
                    ba = (uint8_t)((border_alpha * fall) / 3);
                }
                uint32_t base = blend_sm(fill_col, row[px], fill_alpha);
                row[px] = blend_sm(border_col, base, ba);
            } else {
                uint8_t fa = fill_alpha;
                if (rad > 0 && dist == rad) {
                    fa = (uint8_t)((fill_alpha * 180) / 255);
                }
                row[px] = blend_sm(fill_col, row[px], fa);
            }
        }
    }
}

static void draw_sm_text_box(int start_x, int start_y, const char *str, uint32_t col,
                             uint32_t *fb, uint32_t pitch,
                             int clip_l, int clip_t, int clip_r, int clip_b) {
    (void)clip_t;
    (void)clip_b;
    if (!str || !*str) return;
    vbe_draw_smooth_string(start_x, start_y, str, 1, col, fb, pitch, clip_l, MENU_Y + 4, clip_r, MENU_Y + MENU_H - 4);
}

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
    if (!menu_open) {
        hover_rail = -1;
        hover_app = -1;
        hover_tile = -1;
    }
}

int start_menu_is_open(void) {
    return menu_open;
}

void start_menu_close(void) {
    menu_open = 0;
    hover_rail = -1;
    hover_app = -1;
    hover_tile = -1;
}

void start_menu_set_hover(int mx, int my) {
    hover_rail = -1;
    hover_app = -1;
    hover_tile = -1;
    if (!menu_open) return;

    for (int r = 0; r < 5; r++) {
        int ry = MENU_Y + 18 + (r * 58);
        if (mx >= MENU_X + 10 && mx <= MENU_X + 44 && my >= ry && my <= ry + 34) {
            hover_rail = r;
            return;
        }
    }

    int rail_w = 54;
    int cx = MENU_X + rail_w + 18;
    int cw = MENU_W - rail_w - 34;
    int left_w = 214;
    int col_y = MENU_Y + 38 + 88 + 12;
    int col_h = (MENU_Y + MENU_H) - col_y - 16;
    int clk_h = 86;
    int apps_y = col_y + clk_h + 12;

    for (int a = 0; a < 4; a++) {
        int ay = apps_y + 12 + (a * 28);
        if (mx >= cx + 10 && mx <= cx + left_w - 10 && my >= ay && my <= ay + 22) {
            hover_app = a;
            return;
        }
    }

    int grid_x = cx + left_w + 14;
    int grid_w = cw - left_w - 14;
    int gap = 12;
    int tile_w = (grid_w - gap) / 2;
    int tile_h = (col_h - (gap * 2)) / 3;

    for (int t = 0; t < 6; t++) {
        int r = t / 2;
        int c = t % 2;
        int tx = grid_x + c * (tile_w + gap);
        int ty = col_y + r * (tile_h + gap);
        if (mx >= tx && mx <= tx + tile_w && my >= ty && my <= ty + tile_h) {
            hover_tile = t;
            return;
        }
    }
}

static void plot_sm_px(uint32_t *fb, uint32_t pitch, int x, int y, uint32_t col, uint8_t alpha) {
    if (!fb || alpha == 0 || x < 0 || x >= 1920 || y < 0 || y >= 1080) return;
    uint32_t *dst = fb + (size_t)y * pitch + (size_t)x;
    *dst = blend_sm(col, *dst, alpha);
}

static void fill_sm_rect(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, uint32_t col, uint8_t alpha) {
    for (int dy = 0; dy < h; dy++) {
        for (int dx = 0; dx < w; dx++) {
            plot_sm_px(fb, pitch, x + dx, y + dy, col, alpha);
        }
    }
}

static void plot_aa_px(uint32_t *fb, uint32_t pitch, int x, int y, uint32_t col, uint8_t alpha) {
    plot_sm_px(fb, pitch, x, y, col, alpha);
    uint8_t halo = (uint8_t)(((uint32_t)alpha * 55U) / 255U);
    if (halo > 0) {
        plot_sm_px(fb, pitch, x + 1, y, col, halo);
        plot_sm_px(fb, pitch, x - 1, y, col, halo);
        plot_sm_px(fb, pitch, x, y + 1, col, halo);
        plot_sm_px(fb, pitch, x, y - 1, col, halo);
    }
}

static void draw_tile_icon(uint32_t *fb, uint32_t pitch, int idx, int cx, int top_y, int active, int hovered) {
    uint8_t a = (active || hovered) ? 250U : 220U;
    uint32_t main_col = active ? 0xFFFFFFU : (hovered ? 0x93C5FDU : 0xE2E8F0U);
    uint32_t hi_col = active ? 0xBAE6FDU : 0x1E293BU;
    /* 18x14 icon box centered cleanly on cx */
    int x = cx - 9;
    int y = top_y;

    if (idx == 0) {
        /* Speaker body + horn + sound waves / mute X */
        draw_rounded_card(fb, pitch, x + 2, y + 5, 3, 4, 1, main_col, a, 0U, 0U);
        fill_sm_rect(fb, pitch, x + 5, y + 3, 2, 8, main_col, a);
        fill_sm_rect(fb, pitch, x + 7, y + 2, 2, 10, main_col, a);
        if (active) {
            for (int k = 0; k < 5; k++) {
                plot_aa_px(fb, pitch, x + 11 + k, y + 4 + k, 0xFCA5A5U, a);
                plot_aa_px(fb, pitch, x + 15 - k, y + 4 + k, 0xFCA5A5U, a);
            }
        } else {
            plot_aa_px(fb, pitch, x + 11, y + 5, hi_col, a);
            plot_aa_px(fb, pitch, x + 12, y + 7, hi_col, a);
            plot_aa_px(fb, pitch, x + 11, y + 9, hi_col, a);
            plot_aa_px(fb, pitch, x + 14, y + 3, hi_col, (uint8_t)((a * 185U) / 255U));
            plot_aa_px(fb, pitch, x + 15, y + 7, hi_col, (uint8_t)((a * 185U) / 255U));
            plot_aa_px(fb, pitch, x + 14, y + 11, hi_col, (uint8_t)((a * 185U) / 255U));
        }
    } else if (idx == 1) {
        /* Accent palette: layered rounded swatches + accent dot */
        draw_rounded_card(fb, pitch, x + 2, y + 2, 9, 7, 3, main_col, a, hi_col, 150U);
        draw_rounded_card(fb, pitch, x + 7, y + 5, 9, 7, 3, hi_col, a, 0xFFFFFFU, 170U);
        fill_sm_rect(fb, pitch, x + 10, y + 8, 3, 2, active ? 0x2563EBU : 0x1E293BU, 210U);
    } else if (idx == 2) {
        /* Layout density: mini window frame + rows (tighter when Compact) */
        draw_rounded_card(fb, pitch, x + 3, y + 1, 12, 12, 2, main_col, 45U, main_col, a);
        fill_sm_rect(fb, pitch, x + 4, y + 2, 10, 2, hi_col, a);
        int gap_y = active ? 2 : 3;
        fill_sm_rect(fb, pitch, x + 5, y + 5, 8, 1, main_col, a);
        fill_sm_rect(fb, pitch, x + 5, y + 5 + gap_y, 8, 1, hi_col, a);
        fill_sm_rect(fb, pitch, x + 5, y + 5 + (gap_y * 2), 6, 1, main_col, a);
    } else if (idx == 3) {
        /* Day / Night: crescent moon + twinkle star */
        draw_rounded_card(fb, pitch, x + 3, y + 2, 10, 10, 5, main_col, a, hi_col, 150U);
        draw_rounded_card(fb, pitch, x + 8, y + 2, 6, 8, 4, active ? 0x1E3A8AU : 0x1E293BU, 248U, 0U, 0U);
        plot_aa_px(fb, pitch, x + 15, y + 3, hi_col, a);
        plot_aa_px(fb, pitch, x + 14, y + 5, hi_col, (uint8_t)((a * 170U) / 255U));
    } else if (idx == 4) {
        /* Hints / Beacon: bulb dome + base + outer rays */
        draw_rounded_card(fb, pitch, x + 5, y + 2, 8, 7, 4, main_col, 80U, main_col, a);
        fill_sm_rect(fb, pitch, x + 7, y + 9, 4, 2, hi_col, a);
        fill_sm_rect(fb, pitch, x + 8, y + 11, 2, 2, main_col, a);
        plot_aa_px(fb, pitch, x + 9, y + 0, hi_col, a);
        plot_aa_px(fb, pitch, x + 2, y + 5, hi_col, a);
        plot_aa_px(fb, pitch, x + 15, y + 5, hi_col, a);
    } else {
        /* Power / Balanced: battery bar + bolt/pulse */
        draw_rounded_card(fb, pitch, x + 2, y + 3, 12, 8, 2, main_col, 55U, main_col, a);
        fill_sm_rect(fb, pitch, x + 14, y + 5, 2, 4, main_col, a);
        int bar_w = active ? 4 : 8;
        draw_rounded_card(fb, pitch, x + 4, y + 5, bar_w, 4, 1, hi_col, a, 0U, 0U);
        plot_aa_px(fb, pitch, x + 9, y + 1, hi_col, a);
        plot_aa_px(fb, pitch, x + 9, y + 12, hi_col, a);
    }
}

static void draw_app_row_badge(uint32_t *fb, uint32_t pitch, int app_idx, int x, int y, int hovered) {
    uint32_t col = hovered ? 0xFFFFFFU : 0x93C5FDU;
    uint8_t a = hovered ? 245U : 210U;
    draw_rounded_card(fb, pitch, x, y, 14, 14, 4, hovered ? 0x2563EBU : 0x131B2CU, 220U, col, 130U);
    if (app_idx == 0) {
        /* Terminal prompt >_ */
        plot_aa_px(fb, pitch, x + 4, y + 5, col, a);
        plot_aa_px(fb, pitch, x + 5, y + 6, col, a);
        plot_aa_px(fb, pitch, x + 4, y + 7, col, a);
        fill_sm_rect(fb, pitch, x + 7, y + 8, 3, 1, col, a);
    } else if (app_idx == 1) {
        /* Task Manager pulse bars */
        fill_sm_rect(fb, pitch, x + 3, y + 8, 2, 3, col, a);
        fill_sm_rect(fb, pitch, x + 6, y + 5, 2, 6, col, a);
        fill_sm_rect(fb, pitch, x + 9, y + 3, 2, 8, col, a);
    } else if (app_idx == 2) {
        /* Notepad doc lines */
        draw_rounded_card(fb, pitch, x + 3, y + 3, 8, 8, 2, col, 60U, col, a);
        fill_sm_rect(fb, pitch, x + 5, y + 5, 4, 1, col, a);
        fill_sm_rect(fb, pitch, x + 5, y + 8, 4, 1, col, a);
    } else {
        /* About (i) badge */
        fill_sm_rect(fb, pitch, x + 6, y + 4, 2, 1, col, a);
        fill_sm_rect(fb, pitch, x + 6, y + 6, 2, 5, col, a);
    }
}

static void draw_toggle_tile(uint32_t *fb, uint32_t pitch, int idx, int x, int y, int w, int h,
                             const char *label, int active, int hovered) {
    uint32_t fill_col = active ? (hovered ? 0x3B82F6U : 0x2563EBU)
                               : (hovered ? 0x273549U : 0x131B2CU);
    uint8_t fill_a = active ? 238U : (hovered ? 228U : 214U);
    uint32_t border_col = active ? 0xBAE6FDU : (hovered ? 0x93C5FDU : 0x263244U);
    uint8_t border_a = (active || hovered) ? 200U : 140U;
    uint32_t text_col = (active || hovered) ? 0xFFFFFFU : 0xE2E8F0U;

    draw_rounded_card(fb, pitch, x, y, w, h, 12, fill_col, fill_a, border_col, border_a);

    /* Subtle top inner highlight along pill edge */
    if (w > 10 && h > 4) {
        draw_rounded_card(fb, pitch, x + 4, y + 1, w - 8, 2, 1,
                          active ? 0xE0F2FEU : 0x1E293BU, active ? 95U : 45U, 0x000000U, 0U);
    }

    int has_icon = (h >= 36);
    int icon_top = y + (h / 2) - 16;
    if (icon_top < y + 5) icon_top = y + 5;
    if (has_icon) {
        draw_tile_icon(fb, pitch, idx, x + (w / 2), icon_top, active, hovered);
    }

    int lw = vbe_measure_smooth_string(label, 1);
    int tx = x + ((w - lw) / 2);
    if (tx < x + 10) tx = x + 10;
    int ty = has_icon ? (icon_top + 25) : (y + (h / 2) + 4);
    if (ty > y + h - 7) ty = y + h - 7;
    draw_sm_text_box(tx, ty, label, text_col, fb, pitch, x + 8, y + 6, x + w - 8, y + h - 6);
}

static const char *rail_tab_label(int r) {
    if (r == 0) return "Terminal";
    if (r == 1) return "Task Manager";
    if (r == 2) return "Notepad";
    if (r == 3) return "About Strata";
    if (r == 4) return "Power";
    return "";
}

static void draw_header_mini_icons(uint32_t *fb, uint32_t pitch, int right_x, int top_y) {
    /* Settings gear dot cluster, power ring, and close cross */
    int sz = 20;
    int gap = 6;
    int x_close = right_x - sz;
    int x_power = x_close - gap - sz;
    int x_gear  = x_power - gap - sz;

    draw_rounded_card(fb, pitch, x_gear, top_y, sz, sz, 6, 0x131B2CU, 210U, 0x263244U, 130U);
    fill_sm_rect(fb, pitch, x_gear + 8, top_y + 8, 4, 4, 0xCBD5E1U, 230U);
    plot_sm_px(fb, pitch, x_gear + 9, top_y + 6, 0x93C5FDU, 230U);
    plot_sm_px(fb, pitch, x_gear + 9, top_y + 13, 0x93C5FDU, 230U);
    plot_sm_px(fb, pitch, x_gear + 6, top_y + 9, 0x93C5FDU, 230U);
    plot_sm_px(fb, pitch, x_gear + 13, top_y + 9, 0x93C5FDU, 230U);

    draw_rounded_card(fb, pitch, x_power, top_y, sz, sz, 6, 0x131B2CU, 210U, 0x263244U, 130U);
    fill_sm_rect(fb, pitch, x_power + 7, top_y + 8, 6, 5, 0xFBBF24U, 225U);
    fill_sm_rect(fb, pitch, x_power + 8, top_y + 9, 4, 3, 0x131B2CU, 240U);
    fill_sm_rect(fb, pitch, x_power + 9, top_y + 6, 2, 4, 0xFBBF24U, 235U);

    draw_rounded_card(fb, pitch, x_close, top_y, sz, sz, 6, 0x2A1620U, 215U, 0xFB7185U, 140U);
    for (int i = 0; i < 6; i++) {
        plot_sm_px(fb, pitch, x_close + 7 + i, top_y + 7 + i, 0xFDA4AFU, 240U);
        plot_sm_px(fb, pitch, x_close + 12 - i, top_y + 7 + i, 0xFDA4AFU, 240U);
    }
}

void start_menu_draw(void) {
    if (!menu_open) return;

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    tog_mute = sound_is_muted();

    int mx = MENU_X;
    int my = MENU_Y;
    int mw = MENU_W;
    int mh = MENU_H;

    /* Drop shadow + solid-backed frosted slate container to prevent text bleed-through */
    draw_rounded_card(fb, pitch, mx + 5, my + 6, mw, mh, 18, 0x010409U, 165U, 0x010409U, 0U);
    draw_rounded_card(fb, pitch, mx, my, mw, mh, 18, 0x0B1221U, 252U, 0x64748BU, 155U);

    /* Left narrow navigation rail */
    int rail_w = 54;
    draw_rounded_card(fb, pitch, mx + 4, my + 4, rail_w - 4, mh - 8, 15, 0x070C18U, 245U, 0x263244U, 110U);

    for (int r = 0; r < 5; r++) {
        int ry = my + 18 + (r * 58);
        int is_sel = (active_rail_tab == r);
        int is_hov = (hover_rail == r);

        uint32_t r_fill = is_sel ? 0x2563EBU : (is_hov ? 0x273549U : 0x131B2CU);
        uint8_t r_alpha = is_sel ? 235U : (is_hov ? 220U : 185U);
        uint32_t r_bdr = is_sel ? 0x93C5FDU : (is_hov ? 0x93C5FDU : 0x263244U);
        uint8_t r_ba = (is_sel || is_hov) ? 190U : 115U;

        draw_rounded_card(fb, pitch, mx + 10, ry, 34, 34, 10, r_fill, r_alpha, r_bdr, r_ba);

        uint32_t dot_col = (r == 4) ? 0xF87171U : ((is_sel || is_hov) ? 0xFFFFFFU : 0x94A3B8U);
        draw_rounded_card(fb, pitch, mx + 23, ry + 13, 8, 8, 3, dot_col, 245U, dot_col, 0U);
    }

    int cx = mx + rail_w + 18;
    int cw = mw - rail_w - 34;

    draw_sm_text_box(cx, my + 18, "Strata Control", 0xF8FAFCU, fb, pitch, cx, my + 8, cx + cw - 76, my + 40);
    draw_header_mini_icons(fb, pitch, cx + cw, my + 9);

    if (hover_rail >= 0 && hover_rail < 5) {
        const char *r_lbl = rail_tab_label(hover_rail);
        if (r_lbl && *r_lbl) {
            int lw = vbe_measure_smooth_string(r_lbl, 1);
            int pill_w = lw + 18;
            int pill_h = 22;
            int pill_x = mx + rail_w + 6;
            int pill_y = my + 24 + (hover_rail * 58);
            draw_rounded_card(fb, pitch, pill_x + 2, pill_y + 2, pill_w, pill_h, 8, 0x020617U, 180U, 0x020617U, 0U);
            draw_rounded_card(fb, pitch, pill_x, pill_y, pill_w, pill_h, 8, 0x0A0F1AU, 248U, 0x93C5FDU, 185U);
            draw_sm_text_box(pill_x + 9, pill_y + 15, r_lbl, 0xF8FAFCU, fb, pitch,
                             pill_x + 4, pill_y + 2, pill_x + pill_w - 4, pill_y + pill_h - 2);
        }
    }

    /* Top session banner card with subtle horizon gradient band */
    int banner_y = my + 38;
    int banner_h = 88;
    draw_rounded_card(fb, pitch, cx, banner_y, cw, banner_h, 14, 0x131B2CU, 238U, 0x263244U, 150U);
    if (cw > 16 && banner_h > 20) {
        draw_rounded_card(fb, pitch, cx + 4, banner_y + 4, cw - 8, 22, 10, 0x0EA5E9U, 34U, 0x000000U, 0U);
        draw_rounded_card(fb, pitch, cx + 8, banner_y + 26, cw - 16, 12, 6, 0x2563EBU, 24U, 0x000000U, 0U);
    }

    draw_rounded_card(fb, pitch, cx + 14, banner_y + 20, 48, 48, 12, 0x2563EBU, 235U, 0x93C5FDU, 175U);
    int s_w = vbe_measure_smooth_string("S", 1);
    draw_sm_text_box(cx + 14 + ((48 - s_w) / 2), banner_y + 39, "S", 0xFFFFFFU,
                     fb, pitch, cx + 14, banner_y + 20, cx + 62, banner_y + 68);

    int text_l = cx + 76;
    int text_r = cx + cw - 14;
    draw_sm_text_box(text_l, banner_y + 31, "Strata-OS", 0xF8FAFCU, fb, pitch, text_l, banner_y + 14, text_r, banner_y + 40);
    draw_sm_text_box(text_l, banner_y + 49, "Session: Active Glass UI", 0xCBD5E1U, fb, pitch, text_l, banner_y + 32, text_r, banner_y + 56);
    draw_sm_text_box(text_l, banner_y + 67, "1920x1080 Frosted Slate", 0x93C5FDU, fb, pitch, text_l, banner_y + 50, text_r, banner_y + 76);

    /* Left column: clock card + isolated apps card */
    int left_w = 214;
    int col_y = banner_y + banner_h + 12;
    int col_h = (my + mh) - col_y - 16;

    int clk_h = 86;
    draw_rounded_card(fb, pitch, cx, col_y, left_w, clk_h, 14, 0x131B2CU, 238U, 0x263244U, 150U);

    unsigned char hh = bcd2bin_sm(cmos_read_sm(0x04));
    unsigned char mm = bcd2bin_sm(cmos_read_sm(0x02));
    unsigned char day = bcd2bin_sm(cmos_read_sm(0x07));
    unsigned char mon = bcd2bin_sm(cmos_read_sm(0x08));
    unsigned char yr = bcd2bin_sm(cmos_read_sm(0x09));

    char clock_buf[6];
    clock_buf[0] = '0' + (hh / 10);
    clock_buf[1] = '0' + (hh % 10);
    clock_buf[2] = ':';
    clock_buf[3] = '0' + (mm / 10);
    clock_buf[4] = '0' + (mm % 10);
    clock_buf[5] = '\0';

    static const char *months[12] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    const char *m_str = (mon >= 1 && mon <= 12) ? months[mon - 1] : "Dec";
    char date_buf[16];
    date_buf[0] = (day >= 10) ? (char)('0' + (day / 10)) : ' ';
    date_buf[1] = (char)('0' + (day % 10));
    date_buf[2] = ' ';
    date_buf[3] = m_str[0];
    date_buf[4] = m_str[1];
    date_buf[5] = m_str[2];
    date_buf[6] = ' ';
    date_buf[7] = '2';
    date_buf[8] = '0';
    date_buf[9] = (char)('0' + (yr / 10));
    date_buf[10] = (char)('0' + (yr % 10));
    date_buf[11] = '\0';

    draw_sm_text_box(cx + 16, col_y + 27, clock_buf, 0xF8FAFCU, fb, pitch, cx + 10, col_y + 8, cx + left_w - 10, col_y + 38);
    draw_sm_text_box(cx + 16, col_y + 47, date_buf, 0x93C5FDU, fb, pitch, cx + 10, col_y + 34, cx + left_w - 10, col_y + 58);
    draw_sm_text_box(cx + 16, col_y + 67, tog_mute ? "Audio Muted" : "Audio Ready", 0x94A3B8U, fb, pitch, cx + 10, col_y + 54, cx + left_w - 10, col_y + 80);

    /* Apps launcher section: opaque slate card so underlying windows never overlap */
    int apps_y = col_y + clk_h + 12;
    int apps_h = col_h - clk_h - 12;
    draw_rounded_card(fb, pitch, cx, apps_y, left_w, apps_h, 14, 0x0A0F1AU, 252U, 0x263244U, 150U);

    const char *app_labels[4] = { "Terminal", "Task Manager", "Notepad", "About Strata" };
    int step_y = 28;
    for (int a = 0; a < 4; a++) {
        int ay = apps_y + 12 + (a * step_y);
        if (ay + 22 > apps_y + apps_h - 6) break;
        int is_hov = (hover_app == a);
        if (is_hov) {
            draw_rounded_card(fb, pitch, cx + 8, ay - 2, left_w - 16, 24, 8,
                              0x2563EBU, 230U, 0x93C5FDU, 180U);
        }
        draw_app_row_badge(fb, pitch, a, cx + 14, ay + 2, is_hov);
        draw_sm_text_box(cx + 34, ay + 13, app_labels[a], is_hov ? 0xFFFFFFU : 0xE2E8F0U,
                         fb, pitch, cx + 30, ay - 2, cx + left_w - 12, ay + 22);
    }

    /* Right column: 2x3 quick-toggle grid */
    int grid_x = cx + left_w + 14;
    int grid_w = cw - left_w - 14;
    int gap = 12;
    int tile_w = (grid_w - gap) / 2;
    int tile_h = (col_h - (gap * 2)) / 3;

    const char *tile_titles[6] = {
        tog_mute ? "Muted" : "Audio",
        tog_accent ? "Accent On" : "Accent Off",
        tog_compact ? "Compact" : "Standard",
        tog_night_tint ? "Night Tint" : "Day Slate",
        tog_hints ? "Hints On" : "Hints Off",
        tog_power_save ? "Power Saver" : "Balanced"
    };
    int tile_states[6] = {
        tog_mute, tog_accent, tog_compact, tog_night_tint, tog_hints, tog_power_save
    };

    for (int t = 0; t < 6; t++) {
        int r = t / 2;
        int c = t % 2;
        int tx = grid_x + c * (tile_w + gap);
        int ty = col_y + r * (tile_h + gap);
        draw_toggle_tile(fb, pitch, t, tx, ty, tile_w, tile_h, tile_titles[t], tile_states[t], hover_tile == t);
    }
}

void start_menu_handle_click(int mx, int my) {
    if (!menu_open) return;

    start_menu_set_hover(mx, my);

    if (mx < MENU_X || mx > MENU_X + MENU_W || my < MENU_Y || my > MENU_Y + MENU_H) {
        return;
    }

    for (int r = 0; r < 5; r++) {
        int ry = MENU_Y + 18 + (r * 58);
        if (mx >= MENU_X + 10 && mx <= MENU_X + 44 && my >= ry && my <= ry + 34) {
            active_rail_tab = r;
            if (r == 0) {
                open_menu_window(&terminal_win);
                menu_open = 0;
            } else if (r == 1) {
                open_menu_window(&taskmgr_win);
                menu_open = 0;
            } else if (r == 2) {
                Window *np = notepad_spawn("UNTITLED.TXT", "");
                open_menu_window(np);
                menu_open = 0;
            } else if (r == 3) {
                open_menu_window(&about_win);
                menu_open = 0;
            } else if (r == 4) {
                if (session_has_role(STRATA_ROLE_ROOT)) {
                    shutdown_dialog_open();
                } else {
                    session_deny("System shutdown requires root");
                }
            }
            return;
        }
    }

    int rail_w = 54;
    int cx = MENU_X + rail_w + 18;
    int cw = MENU_W - rail_w - 34;
    int left_w = 214;
    int col_y = MENU_Y + 42 + 78 + 14;
    int col_h = (MENU_Y + MENU_H) - col_y - 16;
    int apps_y = col_y + 86 + 12;

    for (int a = 0; a < 4; a++) {
        int ay = apps_y + 12 + (a * 28);
        if (mx >= cx + 10 && mx <= cx + left_w - 10 && my >= ay && my <= ay + 22) {
            if (a == 0) open_menu_window(&terminal_win);
            else if (a == 1) open_menu_window(&taskmgr_win);
            else if (a == 2) {
                Window *np = notepad_spawn("UNTITLED.TXT", "");
                open_menu_window(np);
            } else if (a == 3) open_menu_window(&about_win);
            menu_open = 0;
            return;
        }
    }

    int grid_x = cx + left_w + 14;
    int grid_w = cw - left_w - 14;
    int gap = 12;
    int tile_w = (grid_w - gap) / 2;
    int tile_h = (col_h - (gap * 2)) / 3;

    for (int t = 0; t < 6; t++) {
        int r = t / 2;
        int c = t % 2;
        int tx = grid_x + c * (tile_w + gap);
        int ty = col_y + r * (tile_h + gap);
        if (mx >= tx && mx <= tx + tile_w && my >= ty && my <= ty + tile_h) {
            if (t == 0) {
                tog_mute = sound_toggle_mute();
            } else if (t == 1) {
                tog_accent = !tog_accent;
            } else if (t == 2) {
                tog_compact = !tog_compact;
            } else if (t == 3) {
                tog_night_tint = !tog_night_tint;
            } else if (t == 4) {
                tog_hints = !tog_hints;
            } else if (t == 5) {
                tog_power_save = !tog_power_save;
            }
            sound_play_click();
            return;
        }
    }
}
