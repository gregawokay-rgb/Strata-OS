#include <stdint.h>
#include "../include/session.h"
#include "../include/vbe.h"
#include "../include/rtc.h"

extern void disk_read_sector(unsigned int lba, unsigned char *buffer);
extern uint32_t *bg_stage_buffer(void);
extern void bg_stage_reset(void);
extern int bg_stage_load_lba(unsigned int start_lba);


SessionState strata_session;

static int btn_x = 970;
static int btn_y = 568;
static int btn_w = 130;
static int btn_h = 38;

static void copy_str(char *dst, const char *src, int max_len) {
    int i = 0;
    while (src && src[i] != '\0' && i < max_len - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int str_eq(const char *a, const char *b) {
    int i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) return 0;
        i++;
    }
    return a[i] == b[i];
}

static void fill_rect(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, uint32_t col) {
    for (int y = y0; y < y0 + h; y++) {
        if (y < 0 || y >= 1080) continue;
        for (int x = x0; x < x0 + w; x++) {
            if (x < 0 || x >= 1920) continue;
            fb[y * pitch + x] = col;
        }
    }
}

static void __attribute__((unused)) draw_rect_border(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, uint32_t col) {
    fill_rect(fb, pitch, x0, y0, w, 2, col);
    fill_rect(fb, pitch, x0, y0 + h - 2, w, 2, col);
    fill_rect(fb, pitch, x0, y0, 2, h, col);
    fill_rect(fb, pitch, x0 + w - 2, y0, 2, h, col);
}

static void draw_text(int x, int y, const char *s, uint32_t col, uint32_t *fb, uint32_t pitch) {
    if (!s) return;
    int cx = x;
    for (int i = 0; s[i] != '\0'; i++) {
        cx += vbe_draw_term_text(cx, y, s[i], col, fb, pitch, 0, 0, 1920, 1080);
    }
}


static void draw_login_background(uint32_t *fb, uint32_t pitch) {
    if (!fb) return;

    static int login_bg_cached = 0;
    static int has_pixels = 0;
    if (!login_bg_cached) {
        has_pixels = bg_stage_load_lba(24576u);
        login_bg_cached = 1;
    }
    if (!has_pixels) {
        for (int y = 0; y < 1080; y++) {
            uint32_t r = (uint32_t)(10 + (y * 14) / 1080);
            uint32_t g = (uint32_t)(16 + (y * 28) / 1080);
            uint32_t b = (uint32_t)(34 + (y * 46) / 1080);
            uint32_t col = 0xFF000000U | (r << 16) | (g << 8) | b;
            for (int x = 0; x < 1920; x++) {
                fb[(size_t)y * pitch + (size_t)x] = col;
            }
        }
        return;
    }

    const uint32_t *src = bg_stage_buffer();
    for (int y = 0; y < 1080; y++) {
        for (int x = 0; x < 1920; x++) {
            fb[(size_t)y * pitch + (size_t)x] = src[(size_t)y * 1920 + (size_t)x];
        }
    }
}
static const StrataUser strata_users[3] = {
    { 1000, "user",  "1234", STRATA_ROLE_USER  },
    { 100,  "admin", "4321", STRATA_ROLE_ADMIN },
    { 0,    "root",  "0000", STRATA_ROLE_ROOT  },
};

int session_user_count(void) {
    return 3;
}

const StrataUser *session_get_user(int index) {
    if (index < 0 || index >= 3) return 0;
    return &strata_users[index];
}

const char *session_role_name(UserRole role) {
    if (role == STRATA_ROLE_ROOT) return "root";
    if (role == STRATA_ROLE_ADMIN) return "admin";
    return "user";
}

UserRole session_get_role(void) {
    return strata_session.role;
}

int session_has_role(UserRole required_role) {
    if (strata_session.locked) return 0;
    return (int)strata_session.role >= (int)required_role;
}

void session_deny(const char *action_desc) {
    copy_str(strata_session.last_denied_msg,
             action_desc ? action_desc : "Permission denied",
             sizeof(strata_session.last_denied_msg));
    copy_str(strata_session.status_msg,
             "Access denied: insufficient role",
             sizeof(strata_session.status_msg));
}

int session_select_user(int index) {
    if (index < 0 || index >= 3) return 0;
    const StrataUser *u = &strata_users[index];
    strata_session.selected_user_idx = index;
    strata_session.uid = u->uid;
    strata_session.role = u->role;
    copy_str(strata_session.active_user, u->username, sizeof(strata_session.active_user));
    copy_str(strata_session.pin_code, u->pin, sizeof(strata_session.pin_code));
    strata_session.entered_pin[0] = '\0';
    strata_session.pin_len = 0;
    copy_str(strata_session.status_msg, "Enter PIN and press Enter", sizeof(strata_session.status_msg));
    return 1;
}

static void submit_pin(void) {
    strata_session.entered_pin[strata_session.pin_len] = '\0';
    if (str_eq(strata_session.entered_pin, strata_session.pin_code)) {
        strata_session.locked = 0;
        bg_stage_reset();
        strata_session.pin_len = 0;
        strata_session.entered_pin[0] = '\0';
        strata_session.last_denied_msg[0] = '\0';
        copy_str(strata_session.status_msg, "Unlocked", sizeof(strata_session.status_msg));
    } else {
        strata_session.pin_len = 0;
        strata_session.entered_pin[0] = '\0';
        copy_str(strata_session.status_msg, "Incorrect PIN for selected account", sizeof(strata_session.status_msg));
    }
}

void session_init(void) {
    strata_session.locked = 1;
        bg_stage_reset();
    strata_session.last_denied_msg[0] = '\0';
    session_select_user(0);
    copy_str(strata_session.status_msg, "Enter PIN (1234) and press Enter", sizeof(strata_session.status_msg));
}

void session_lock(void) {
    strata_session.locked = 1;
    strata_session.entered_pin[0] = '\0';
    strata_session.pin_len = 0;
    copy_str(strata_session.status_msg, "Session locked - enter PIN", sizeof(strata_session.status_msg));
}

void session_unlock_force(void) {
    strata_session.locked = 0;
    strata_session.entered_pin[0] = '\0';
    strata_session.pin_len = 0;
}

int session_is_locked(void) {
    return strata_session.locked != 0;
}

static int tab_x[3] = { 810, 905, 1000 };
static int tab_y = 432;
static int tab_w = 86;
static int tab_h = 26;

static uint32_t role_accent_color(UserRole role) {
    if (role == STRATA_ROLE_ROOT) return 0xF43F5E;
    if (role == STRATA_ROLE_ADMIN) return 0xF59E0B;
    return 0x38BDF8;
}

void session_handle_key(char c) {
    if (!strata_session.locked) return;

    if (c == '\t') {
        int next = (strata_session.selected_user_idx + 1) % session_user_count();
        session_select_user(next);
        return;
    }

    if (c == '\n' || c == '\r') {
        submit_pin();
        return;
    }

    if (c == '\b' || c == 127) {
        if (strata_session.pin_len > 0) {
            strata_session.pin_len--;
            strata_session.entered_pin[strata_session.pin_len] = '\0';
        }
        return;
    }

    if (c >= 32 && c <= 126 && strata_session.pin_len < (int)sizeof(strata_session.entered_pin) - 1) {
        strata_session.entered_pin[strata_session.pin_len++] = c;
        strata_session.entered_pin[strata_session.pin_len] = '\0';
    }
}

void session_handle_click(int mx, int my) {
    if (!strata_session.locked) return;

    for (int i = 0; i < session_user_count(); i++) {
        if (mx >= tab_x[i] && mx <= tab_x[i] + tab_w && my >= tab_y && my <= tab_y + tab_h) {
            session_select_user(i);
            return;
        }
    }

    if (mx >= btn_x && mx <= btn_x + btn_w && my >= btn_y && my <= btn_y + btn_h) {
        submit_pin();
    }
}

static int is_inside_round_rect(int px, int py, int x, int y, int w, int h, int r) {
    if (px < x || px >= x + w || py < y || py >= y + h) return 0;
    if (r <= 0) return 1;

    int cx = 0, cy = 0, in_corner = 0;
    if (px < x + r && py < y + r) {
        cx = x + r - 1; cy = y + r - 1; in_corner = 1;
    } else if (px >= x + w - r && py < y + r) {
        cx = x + w - r; cy = y + r - 1; in_corner = 1;
    } else if (px < x + r && py >= y + h - r) {
        cx = x + r - 1; cy = y + h - r; in_corner = 1;
    } else if (px >= x + w - r && py >= y + h - r) {
        cx = x + w - r; cy = y + h - r; in_corner = 1;
    }

    if (!in_corner) return 1;
    int dx = px - cx;
    int dy = py - cy;
    return (dx * dx + dy * dy) <= (r * r);
}

static void fill_glass_round_rect(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, int r, uint32_t color, uint8_t alpha) {
    if (!fb || w <= 0 || h <= 0 || alpha == 0) return;
    int y0 = y < 0 ? 0 : y;
    int y1 = y + h > 1080 ? 1080 : y + h;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w > 1920 ? 1920 : x + w;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * pitch;
        int in_vert_band = (py >= y + r && py < y + h - r);
        for (int px = x0; px < x1; px++) {
            if (!in_vert_band && r > 0 && !is_inside_round_rect(px, py, x, y, w, h, r)) continue;
            row[px] = vbe_blend_pixel(color, row[px], alpha);
        }
    }
}

static void fill_round_rect(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, int r, uint32_t color) {
    if (!fb || w <= 0 || h <= 0) return;
    int y0 = y < 0 ? 0 : y;
    int y1 = y + h > 1080 ? 1080 : y + h;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w > 1920 ? 1920 : x + w;
    uint32_t col = 0xFF000000U | (color & 0x00FFFFFFU);

    for (int py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * pitch;
        int in_vert_band = (py >= y + r && py < y + h - r);
        if (in_vert_band || r <= 0) {
            for (int px = x0; px < x1; px++) {
                row[px] = col;
            }
        } else {
            for (int px = x0; px < x1; px++) {
                if (is_inside_round_rect(px, py, x, y, w, h, r)) {
                    row[px] = col;
                }
            }
        }
    }
}

static void draw_round_rect_border(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, int r, uint32_t color) {
    if (!fb || w <= 0 || h <= 0) return;
    int y0 = y < 0 ? 0 : y;
    int y1 = y + h > 1080 ? 1080 : y + h;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w > 1920 ? 1920 : x + w;
    uint32_t col = 0xFF000000U | (color & 0x00FFFFFFU);

    for (int py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * pitch;
        int near_y_edge = (py <= y + r + 1 || py >= y + h - r - 2);
        for (int px = x0; px < x1; px++) {
            int near_x_edge = (px <= x + r + 1 || px >= x + w - r - 2);
            if (!near_x_edge && !near_y_edge) continue;
            if (!is_inside_round_rect(px, py, x, y, w, h, r)) continue;
            int border = 0;
            if (px == x || px == x + w - 1 || py == y || py == y + h - 1) border = 1;
            else if (!is_inside_round_rect(px - 1, py, x, y, w, h, r) ||
                     !is_inside_round_rect(px + 1, py, x, y, w, h, r) ||
                     !is_inside_round_rect(px, py - 1, x, y, w, h, r) ||
                     !is_inside_round_rect(px, py + 1, x, y, w, h, r)) {
                border = 1;
            }
            if (border) row[px] = col;
        }
    }
}

static void draw_circle_avatar(uint32_t *fb, uint32_t pitch, int cx, int cy, int radius, uint32_t accent) {
    if (!fb || radius <= 0) return;
    int r2 = radius * radius;
    int inner_r = radius - 3;
    int inner_r2 = inner_r > 0 ? inner_r * inner_r : 0;

    int head_cy = cy - radius / 5;
    int head_r = radius / 3;
    int head_r2 = head_r * head_r;

    int sh_cx = cx;
    int sh_cy = cy + (radius * 4) / 5;
    int sh_r = (radius * 7) / 10;
    int sh_r2 = sh_r * sh_r;

    uint32_t acc_col = 0xFF000000U | (accent & 0x00FFFFFFU);
    uint32_t bg_col = 0xFF1E293BU;

    int dy_min = -radius;
    int dy_max = radius;
    if (cy + dy_min < 0) dy_min = -cy;
    if (cy + dy_max >= 1080) dy_max = 1079 - cy;

    int dx_min = -radius;
    int dx_max = radius;
    if (cx + dx_min < 0) dx_min = -cx;
    if (cx + dx_max >= 1920) dx_max = 1919 - cx;

    for (int dy = dy_min; dy <= dy_max; dy++) {
        int py = cy + dy;
        uint32_t *row = fb + (size_t)py * pitch;
        int dy2 = dy * dy;
        int hdy = py - head_cy;
        int hdy2 = hdy * hdy;
        int sdy = py - sh_cy;
        int sdy2 = sdy * sdy;
        int sh_ok_y = (py <= cy + radius - 2);

        for (int dx = dx_min; dx <= dx_max; dx++) {
            int px = cx + dx;
            int d2 = dx * dx + dy2;
            if (d2 > r2) continue;

            if (d2 >= inner_r2) {
                row[px] = acc_col;
                continue;
            }

            int hdx = px - cx;
            int sdx = px - sh_cx;
            if ((hdx * hdx + hdy2) <= head_r2 || (sh_ok_y && (sdx * sdx + sdy2) <= sh_r2)) {
                row[px] = acc_col;
            } else {
                row[px] = bg_col;
            }
        }
    }
}

extern void rtc_get_time(int *hours, int *minutes, int *seconds);
static void format_timer_str(char *out, int cap) {
    if (cap < 9) return;
    int h = 0, m = 0, sec = 0;
    rtc_get_time(&h, &m, &sec);
    if (h < 0) h = 0;
    if (h > 23) h %= 24;
    if (m < 0) m = 0;
    if (m > 59) m %= 60;
    if (sec < 0) sec = 0;
    if (sec > 59) sec %= 60;
    out[0] = (char)('0' + (h / 10));
    out[1] = (char)('0' + (h % 10));
    out[2] = ':';
    out[3] = (char)('0' + (m / 10));
    out[4] = (char)('0' + (m % 10));
    out[5] = ':';
    out[6] = (char)('0' + (sec / 10));
    out[7] = (char)('0' + (sec % 10));
    out[8] = 0;
}

static void __attribute__((unused)) draw_scaled_text(int x, int y, const char *str, int scale, uint32_t color, uint32_t *fb, uint32_t pitch) {
    if (!str || scale < 1 || !fb) return;
    int px = x;
    for (int i = 0; str[i] != 0; i++) {
        char ch = str[i];
        if (ch == '\n') {
            px = x;
            y += 8 * scale + 4;
            continue;
        }
        int cell_w = 8 * scale;
        int cell_h = 8 * scale;
        uint32_t *tmp = (uint32_t *)0;
        (void)cell_w;
        (void)cell_h;
        (void)tmp;
        /* Render each character into a temporary 8x8 pixel buffer via draw_text, then scale up */
        static uint32_t glyph_fb[8 * 8];
        for (int k = 0; k < 64; k++) glyph_fb[k] = 0;
        char single[2];
        single[0] = ch;
        single[1] = 0;
        draw_text(0, 0, single, 0xFFFFFF, glyph_fb, 8);
        for (int gy = 0; gy < 8; gy++) {
            for (int gx = 0; gx < 8; gx++) {
                if (glyph_fb[gy * 8 + gx] != 0) {
                    for (int sy = 0; sy < scale; sy++) {
                        int dy = y + gy * scale + sy;
                        if (dy < 0 || dy >= 1080) continue;
                        for (int sx = 0; sx < scale; sx++) {
                            int dx = px + gx * scale + sx;
                            if (dx >= 0 && dx < 1920) {
                                fb[dy * pitch + dx] = color;
                            }
                        }
                    }
                }
            }
        }
        px += 8 * scale;
    }
}

static void __attribute__((unused)) draw_bold_text(int x, int y, const char *str, uint32_t color, uint32_t *fb, uint32_t pitch) {
    draw_text(x, y, str, color, fb, pitch);
    draw_text(x + 1, y, str, color, fb, pitch);
    draw_text(x, y + 1, str, color, fb, pitch);
}

static void fill_clamped_rect(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, uint32_t color) {
    if (!fb || w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > 1920 ? 1920 : x + w;
    int y1 = y + h > 1080 ? 1080 : y + h;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = &fb[py * pitch];
        for (int px = x0; px < x1; px++) {
            row[px] = color;
        }
    }
}

/* Bold 7-segment digit renderer (segments a..g: top, top-right, bot-right, bot, bot-left, top-left, mid) */
static void draw_bold_digit(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, int t, char ch, uint32_t color) {
    static const unsigned char segs[10] = {
        0x3F, /* 0 */
        0x06, /* 1 */
        0x5B, /* 2 */
        0x4F, /* 3 */
        0x66, /* 4 */
        0x6D, /* 5 */
        0x7D, /* 6 */
        0x07, /* 7 */
        0x7F, /* 8 */
        0x6F  /* 9 */
    };
    if (ch < '0' || ch > '9') return;
    unsigned char mask = segs[ch - '0'];
    int mid_y = y + (h - t) / 2;
    int half_h = (h - t) / 2;

    if (mask & 0x01) fill_clamped_rect(fb, pitch, x + t, y, w - 2 * t, t, color);
    if (mask & 0x02) fill_clamped_rect(fb, pitch, x + w - t, y + t, t, half_h - t / 2, color);
    if (mask & 0x04) fill_clamped_rect(fb, pitch, x + w - t, mid_y + t / 2, t, half_h - t / 2, color);
    if (mask & 0x08) fill_clamped_rect(fb, pitch, x + t, y + h - t, w - 2 * t, t, color);
    if (mask & 0x10) fill_clamped_rect(fb, pitch, x, mid_y + t / 2, t, half_h - t / 2, color);
    if (mask & 0x20) fill_clamped_rect(fb, pitch, x, y + t, t, half_h - t / 2, color);
    if (mask & 0x40) fill_clamped_rect(fb, pitch, x + t, mid_y, w - 2 * t, t, color);
}

static void draw_standalone_clock(uint32_t *fb, uint32_t pitch, const char *time_str, int center_x, int top_y, uint32_t fg, uint32_t shadow) {
    if (!time_str) return;
    int dw = 38;
    int dh = 68;
    int thick = 8;
    int gap = 12;
    int colon_w = 14;
    int total_w = 0;

    for (int i = 0; time_str[i] != 0; i++) {
        if (time_str[i] == ':') total_w += colon_w + gap;
        else total_w += dw + gap;
    }
    if (total_w > gap) total_w -= gap;

    int cx = center_x - total_w / 2;
    for (int i = 0; time_str[i] != 0; i++) {
        char c = time_str[i];
        if (c == ':') {
            int dot_x = cx + colon_w / 2 - thick / 2;
            fill_clamped_rect(fb, pitch, dot_x + 2, top_y + dh / 3 + 2, thick, thick, shadow);
            fill_clamped_rect(fb, pitch, dot_x + 2, top_y + (2 * dh) / 3 + 2, thick, thick, shadow);
            fill_clamped_rect(fb, pitch, dot_x, top_y + dh / 3, thick, thick, fg);
            fill_clamped_rect(fb, pitch, dot_x, top_y + (2 * dh) / 3, thick, thick, fg);
            cx += colon_w + gap;
        } else {
            draw_bold_digit(fb, pitch, cx + 2, top_y + 2, dw, dh, thick, c, shadow);
            draw_bold_digit(fb, pitch, cx, top_y, dw, dh, thick, c, fg);
            cx += dw + gap;
        }
    }
}

void session_draw_overlay(void) {
    if (!strata_session.locked) return;
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();
    int blink_h = 0, blink_m = 0, blink_s = 0;
    rtc_get_time(&blink_h, &blink_m, &blink_s);
    int cursor_on = (blink_s % 2) == 0;

    draw_login_background(fb, pitch);

    /* Subtle dark atmospheric veil so neon highlights pop while keeping the skyline vivid */
    fill_glass_round_rect(fb, pitch, 0, 0, 1920, 1080, 0, 0x050814, 68);

    uint32_t accent = role_accent_color(strata_session.role);
    uint32_t neon_cyan = 0x38BDF8;
    uint32_t neon_violet = 0xA855F7;
    uint32_t sec_pulse = cursor_on ? accent : neon_cyan;

    /* Top greeter bar with dual-tone neon accent strip */
    fill_glass_round_rect(fb, pitch, 0, 0, 1920, 34, 0, 0x090D16, 215);
    fill_glass_round_rect(fb, pitch, 0, 32, 960, 2, 0, neon_cyan, 210);
    fill_glass_round_rect(fb, pitch, 960, 32, 960, 2, 0, neon_violet, 210);
    draw_text(20, 9, "STRATA OS", neon_cyan, fb, pitch);
    draw_text(132, 9, "SESSION GREETER", 0x94A3B8, fb, pitch);
    draw_text(1620, 9, "LOCKED  [TAB: SWITCH]", 0x7DD3FC, fb, pitch);

    /* Larger outer clock frame + nested inner square around the digits */
    char timer_buf[16];
    format_timer_str(timer_buf, sizeof(timer_buf));
    int clk_w = 468;
    int clk_h = 122;
    int clk_x = 960 - clk_w / 2;
    int clk_y = 216;

    fill_glass_round_rect(fb, pitch, clk_x - 5, clk_y - 5, clk_w + 10, clk_h + 10, 18, sec_pulse, 45);
    fill_glass_round_rect(fb, pitch, clk_x + 6, clk_y + 8, clk_w, clk_h, 14, 0x020617, 165);
    fill_glass_round_rect(fb, pitch, clk_x, clk_y, clk_w, clk_h, 14, 0x090F1D, 210);
    draw_round_rect_border(fb, pitch, clk_x, clk_y, clk_w, clk_h, 14, neon_cyan);
    fill_glass_round_rect(fb, pitch, clk_x + 28, clk_y + 2, clk_w - 56, 2, 1, sec_pulse, 225);

    draw_text(clk_x + 18, clk_y + 8, "SYSTEM CLOCK", 0x94A3B8, fb, pitch);
    draw_text(clk_x + clk_w - 64, clk_y + 8, cursor_on ? "RTC" : "SYNC", sec_pulse, fb, pitch);

    /* Inner nested square frame enclosing the clock digits */
    int in_clk_x = clk_x + 14;
    int in_clk_y = clk_y + 26;
    int in_clk_w = clk_w - 28;
    int in_clk_h = clk_h - 36;
    fill_glass_round_rect(fb, pitch, in_clk_x, in_clk_y, in_clk_w, in_clk_h, 10, 0x050811, 215);
    draw_round_rect_border(fb, pitch, in_clk_x, in_clk_y, in_clk_w, in_clk_h, 10, accent);
    draw_standalone_clock(fb, pitch, timer_buf, 960, in_clk_y + 6, 0xF8FAFC, 0x050811);

    /* Neon connector linking the clock module to the login card */
    int conn_y = clk_y + clk_h;
    if (conn_y < 368) {
        fill_glass_round_rect(fb, pitch, 959, conn_y, 2, 368 - conn_y, 0, sec_pulse, 185);
    }

    /* Centered frosted-glass login card with dual-tone neon rim */
    int card_x = 620;
    int card_y = 368;
    int card_w = 680;
    int card_h = 334;

    fill_glass_round_rect(fb, pitch, card_x - 5, card_y - 5, card_w + 10, card_h + 10, 20, accent, 48);
    fill_glass_round_rect(fb, pitch, card_x + 8, card_y + 10, card_w, card_h, 16, 0x020617, 175);
    fill_glass_round_rect(fb, pitch, card_x, card_y, card_w, card_h, 16, 0x0B1220, 224);
    draw_round_rect_border(fb, pitch, card_x, card_y, card_w, card_h, 16, 0x1E293B);
    draw_round_rect_border(fb, pitch, card_x + 4, card_y + 4, card_w - 8, card_h - 8, 13, 0x172554);
    fill_glass_round_rect(fb, pitch, card_x + 28, card_y + 2, (card_w - 56) / 2, 2, 1, neon_cyan, 225);
    fill_glass_round_rect(fb, pitch, card_x + 28 + (card_w - 56) / 2, card_y + 2, (card_w - 56) / 2, 2, 1, neon_violet, 225);

    /* Left column: avatar halo, username label, and role pill */
    int left_cx = card_x + 92;
    int av_cy = card_y + 98;
    fill_glass_round_rect(fb, pitch, left_cx - 62, av_cy - 62, 124, 124, 62, accent, 65);
    draw_circle_avatar(fb, pitch, left_cx, av_cy, 54, accent);

    const char *active_user = "user";
    const StrataUser *cur_u = session_get_user(strata_session.selected_user_idx);
    if (cur_u && cur_u->username[0] != '\0') {
        active_user = cur_u->username;
    }
    draw_text(card_x + 34, card_y + 164, active_user, 0xF8FAFC, fb, pitch);

    const char *rname = session_role_name(strata_session.role);
    int badge_x = card_x + 34;
    int badge_y = card_y + 190;
    int badge_w = 116;
    int badge_h = 26;
    fill_round_rect(fb, pitch, badge_x, badge_y, badge_w, badge_h, 13, 0x111827);
    draw_round_rect_border(fb, pitch, badge_x, badge_y, badge_w, badge_h, 13, accent);
    draw_text(badge_x + 18, badge_y + 6, rname, accent, fb, pitch);

    /* Subtle neon divider between profile panel and controls */
    fill_glass_round_rect(fb, pitch, card_x + 174, card_y + 24, 1, card_h - 48, 0, neon_cyan, 120);

    /* Right column: header, account pills, PIN box, feedback, and Unlock CTA */
    int col_x = card_x + 198;
    draw_text(col_x, card_y + 22, "Sign in to Strata", 0xF8FAFC, fb, pitch);
    draw_text(col_x, card_y + 44, "Choose an account and enter your PIN", 0x94A3B8, fb, pitch);

    tab_y = card_y + 72;
    for (int i = 0; i < session_user_count() && i < 3; i++) {
        const StrataUser *u = session_get_user(i);
        if (!u) continue;
        tab_x[i] = col_x + i * 146;
        tab_w = 136;
        tab_h = 30;
        int selected = (i == strata_session.selected_user_idx);
        uint32_t u_acc = role_accent_color(u->role);
        uint32_t pill_bg = selected ? 0x172554 : 0x090D16;
        uint32_t pill_bd = selected ? u_acc : 0x263248;
        uint32_t pill_fg = selected ? 0xF8FAFC : 0x94A3B8;
        fill_round_rect(fb, pitch, tab_x[i], tab_y, tab_w, tab_h, 8, pill_bg);
        draw_round_rect_border(fb, pitch, tab_x[i], tab_y, tab_w, tab_h, 8, pill_bd);
        draw_text(tab_x[i] + 14, tab_y + 8, u->username, pill_fg, fb, pitch);
        if (selected) {
            fill_rect(fb, pitch, tab_x[i] + 10, tab_y + tab_h - 3, tab_w - 20, 2, u_acc);
        }
    }

    int inp_x = col_x;
    int inp_y = card_y + 116;
    int inp_w = 448;
    int inp_h = 46;
    fill_glass_round_rect(fb, pitch, inp_x - 3, inp_y - 3, inp_w + 6, inp_h + 6, 11, accent, 55);
    fill_round_rect(fb, pitch, inp_x, inp_y, inp_w, inp_h, 9, 0x090D16);
    draw_round_rect_border(fb, pitch, inp_x, inp_y, inp_w, inp_h, 9, neon_cyan);

    char masked[17];
    int n = strata_session.pin_len;
    if (n > 16) n = 16;
    for (int i = 0; i < n; i++) masked[i] = '*';
    masked[n] = '\0';
    if (n > 0) {
        draw_text(inp_x + 16, inp_y + 15, masked, neon_cyan, fb, pitch);
    } else {
        draw_text(inp_x + 16, inp_y + 15, "PIN", 0x64748B, fb, pitch);
    }

    if (cursor_on) {
        int cur_x = inp_x + 16 + n * 9;
        if (cur_x < inp_x + inp_w - 16) {
            fill_rect(fb, pitch, cur_x, inp_y + 12, 2, 22, neon_cyan);
        }
    }

    draw_text(col_x, card_y + 174, strata_session.status_msg, 0xCBD5E1, fb, pitch);
    if (strata_session.last_denied_msg[0] != '\0') {
        draw_text(col_x, card_y + 196, strata_session.last_denied_msg, 0xFB7185, fb, pitch);
    }

    draw_text(col_x, card_y + 274, "ENTER: Unlock   TAB: Switch", 0x64748B, fb, pitch);

    btn_w = 144;
    btn_h = 42;
    btn_x = card_x + card_w - btn_w - 34;
    btn_y = card_y + card_h - btn_h - 24;
    fill_glass_round_rect(fb, pitch, btn_x - 2, btn_y - 2, btn_w + 4, btn_h + 4, 11, neon_cyan, 65);
    fill_glass_round_rect(fb, pitch, btn_x, btn_y + 4, btn_w, btn_h, 9, 0x020617, 150);
    fill_round_rect(fb, pitch, btn_x, btn_y, btn_w, btn_h, 9, 0x0284C7);
    draw_round_rect_border(fb, pitch, btn_x, btn_y, btn_w, btn_h, 9, 0x7DD3FC);
    draw_text(btn_x + 38, btn_y + 13, "Unlock", 0xFFFFFF, fb, pitch);
}
