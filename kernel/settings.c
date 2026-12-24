#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/strata_settings.h"
#include "../include/session.h"

#define SETTINGS_FILE_NAME "SETTINGS.CFG"
#define SETTINGS_MAGIC     0x53544E47U /* "STNG" */

typedef struct {
    uint32_t magic;
    int compact_terminal;
    int corner_radius;
    int show_status_hints;
} PersistedSettings;

extern Window settings_win;
extern void query_weather_for_country(const char *location_query);
extern int fs_read_file(const char *filename, unsigned char *buffer, int max_size);
extern int fs_write_file(const char *filename, const unsigned char *buffer, int size);

StrataSettings strata_settings = {
    .compact_terminal = 1,
    .corner_radius = 8,
    .show_status_hints = 1
};

static void apply_default_settings(void) {
    strata_settings.compact_terminal = 1;
    strata_settings.corner_radius = 8;
    strata_settings.show_status_hints = 1;
}

static int sanitize_corner_radius(int r) {
    if (r <= 4) return 4;
    if (r >= 12) return 12;
    return 8;
}

static void strata_settings_save(void) {
    PersistedSettings cfg;
    cfg.magic = SETTINGS_MAGIC;
    cfg.compact_terminal = strata_settings.compact_terminal ? 1 : 0;
    cfg.corner_radius = sanitize_corner_radius(strata_settings.corner_radius);
    cfg.show_status_hints = strata_settings.show_status_hints ? 1 : 0;

    (void)fs_write_file(SETTINGS_FILE_NAME, (const unsigned char *)&cfg, (int)sizeof(cfg));
}

void strata_settings_init(void) {
    apply_default_settings();

    PersistedSettings cfg;
    int n = fs_read_file(SETTINGS_FILE_NAME, (unsigned char *)&cfg, (int)sizeof(cfg));
    if (n == (int)sizeof(cfg) && cfg.magic == SETTINGS_MAGIC) {
        strata_settings.compact_terminal = cfg.compact_terminal ? 1 : 0;
        strata_settings.corner_radius = sanitize_corner_radius(cfg.corner_radius);
        strata_settings.show_status_hints = cfg.show_status_hints ? 1 : 0;
    }
}

static void settings_draw_text(int x, int y, const char *str, uint32_t color, uint32_t *fb, uint32_t pitch) {
    if (!str) return;
    int cx = x;
    for (int i = 0; str[i] != '\0'; i++) {
        cx += vbe_draw_term_text(cx, y, str[i], color, fb, pitch, 0, 0, 1920, 1080);
    }
}

static void fill_panel_rect(int x, int y, int w, int h, uint32_t color, uint8_t alpha, uint32_t *fb, uint32_t pitch) {
    if (!fb || w <= 0 || h <= 0) return;
    uint32_t _a = (uint32_t)(alpha);
    if (_a > 0U) {
        int _ys = (y) < 0 ? 0 : (y);
        int _ye = (y + h) > 1080 ? 1080 : (y + h);
        int _xs = (x) < 0 ? 0 : (x);
        int _xe = (x + w) > 1920 ? 1920 : (x + w);
        if (_a == 255U) {
            uint32_t _solid = 0xFF000000U | ((color) & 0x00FFFFFFU);
            for (int py = _ys; py < _ye; py++) {
                uint32_t *row = fb + (size_t)py * pitch;
                for (int px = _xs; px < _xe; px++) row[px] = _solid;
            }
        } else {
            uint32_t _inv = 255U - _a;
            uint32_t _c = (color);
            uint32_t _rf = ((_c >> 16) & 0xFFU) * _a;
            uint32_t _gf = ((_c >> 8) & 0xFFU) * _a;
            uint32_t _bf = (_c & 0xFFU) * _a;
            for (int py = _ys; py < _ye; py++) {
                uint32_t *row = fb + (size_t)py * pitch;
                for (int px = _xs; px < _xe; px++) {
                    uint32_t _bg = row[px];
                    uint32_t _pr = _rf + ((_bg >> 16) & 0xFFU) * _inv;
                    uint32_t _pg = _gf + ((_bg >> 8) & 0xFFU) * _inv;
                    uint32_t _pb = _bf + (_bg & 0xFFU) * _inv;
                    uint32_t _r = (_pr + 1U + (_pr >> 8)) >> 8;
                    uint32_t _g = (_pg + 1U + (_pg >> 8)) >> 8;
                    uint32_t _b = (_pb + 1U + (_pb >> 8)) >> 8;
                    row[px] = 0xFF000000U | (_r << 16) | (_g << 8) | _b;
                }
            }
        }
    }
}

static void draw_toggle_pill(int x, int y, int w, int h, int active, uint32_t accent, uint32_t *fb, uint32_t pitch) {
    uint32_t bg = active ? accent : 0x1E293B;
    uint32_t rim = active ? 0xBAE6FD : 0x475569;
    for (int py = y; py < y + h; py++) {
        if (py < 0 || py >= 1080) continue;
        uint32_t *row = fb + (size_t)py * pitch;
        for (int px = x; px < x + w; px++) {
            if (px < 0 || px >= 1920) continue;
            uint8_t a = active ? 235 : 215;
            uint32_t col = bg;
            if ((px == x || px == x + w - 1) && (py == y || py == y + h - 1)) {
                a = 85;
            } else if (px == x || px == x + w - 1 || py == y || py == y + h - 1) {
                col = rim;
                a = 195;
            }
            row[px] = vbe_blend_pixel(col, row[px], a);
        }
    }
}

static int clamp_radius(int r) {
    if (r < 4) return 4;
    if (r > 12) return 12;
    return r;
}

static void draw_setting_row(int wx, int wy, int ww, int row_y, const char *label, const char *sub,
                             const char *pill_text, int active, uint32_t accent, uint32_t text_col,
                             uint32_t *fb, uint32_t pitch) {
    (void)wy;
    int card_x = wx + 12;
    int card_w = ww - 24;
    if (card_w < 216) card_w = 216;

    fill_panel_rect(card_x, row_y - 4, card_w, 32, 0x0B1221, 185, fb, pitch);
    fill_panel_rect(card_x, row_y + 27, card_w, 1, 0x1E293B, 175, fb, pitch);

    settings_draw_text(card_x + 10, row_y + 2, label, 0xF1F5F9, fb, pitch);
    if (sub && sub[0] != '\0') {
        settings_draw_text(card_x + 10, row_y + 14, sub, 0x94A3B8, fb, pitch);
    }

    int pill_w = 136;
    if (pill_w > card_w - 130) pill_w = card_w - 130;
    if (pill_w < 92) pill_w = 92;
    int pill_x = card_x + card_w - pill_w - 8;

    draw_toggle_pill(pill_x, row_y - 1, pill_w, 24, active, accent, fb, pitch);
    int tw = vbe_measure_smooth_string(pill_text, 1);
    int tx = pill_x + ((pill_w - tw) / 2);
    if (tx < pill_x + 6) tx = pill_x + 6;
    settings_draw_text(tx, row_y + 5, pill_text, text_col, fb, pitch);
}

static void draw_radius_slider_row(int wx, int ww, int row_y, int radius, uint32_t *fb, uint32_t pitch) {
    int card_x = wx + 12;
    int card_w = ww - 24;
    if (card_w < 216) card_w = 216;

    fill_panel_rect(card_x, row_y - 4, card_w, 32, 0x0B1221, 185, fb, pitch);
    fill_panel_rect(card_x, row_y + 27, card_w, 1, 0x1E293B, 175, fb, pitch);

    settings_draw_text(card_x + 10, row_y + 2, "Window corner radius", 0xF1F5F9, fb, pitch);
    settings_draw_text(card_x + 10, row_y + 14, "Clamped: 4px - 12px", 0x94A3B8, fb, pitch);

    int r = clamp_radius(radius);
    int ctrl_w = 136;
    int ctrl_x = card_x + card_w - ctrl_w - 8;
    int btn_w = 22;

    /* Left (<) button */
    int can_dec = (r > 4);
    draw_toggle_pill(ctrl_x, row_y - 1, btn_w, 24, can_dec, 0x1E293B, fb, pitch);
    settings_draw_text(ctrl_x + 7, row_y + 5, "<", can_dec ? 0x7DD3FC : 0x475569, fb, pitch);

    /* Center capped slider track */
    int track_x = ctrl_x + btn_w + 6;
    int track_w = ctrl_w - (btn_w * 2) - 12;
    int track_y = row_y + 9;
    fill_panel_rect(track_x, track_y, track_w, 4, 0x1E293B, 220, fb, pitch);

    int pct = ((r - 4) * track_w) / 8;
    if (pct < 0) pct = 0;
    if (pct > track_w) pct = track_w;
    fill_panel_rect(track_x, track_y, pct, 4, 0x38BDF8, 235, fb, pitch);

    int knob_x = track_x + pct - 4;
    if (knob_x < track_x) knob_x = track_x;
    if (knob_x > track_x + track_w - 8) knob_x = track_x + track_w - 8;
    draw_toggle_pill(knob_x, row_y + 4, 8, 14, 1, 0x38BDF8, fb, pitch);

    /* Right (>) button */
    int can_inc = (r < 12);
    int right_x = ctrl_x + ctrl_w - btn_w;
    draw_toggle_pill(right_x, row_y - 1, btn_w, 24, can_inc, 0x1E293B, fb, pitch);
    settings_draw_text(right_x + 7, row_y + 5, ">", can_inc ? 0x7DD3FC : 0x475569, fb, pitch);
}

void settings_draw(void) {
    uint32_t *fb = vbe_get_framebuffer();
    if (!fb || !settings_win.visible || settings_win.minimized) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = settings_win.x;
    int wy = settings_win.y;
    int ww = settings_win.width;
    int wh = settings_win.height;

    /* Darker obsidian frosted-glass body + header bar */
    fill_panel_rect(wx + 2, wy + 32, ww - 4, wh - 34, 0x070C18, 222, fb, pitch);
    fill_panel_rect(wx + 12, wy + 38, ww - 24, 42, 0x0B1221, 200, fb, pitch);
    fill_panel_rect(wx + 12, wy + 79, ww - 24, 1, 0x38BDF8, 120, fb, pitch);

    settings_draw_text(wx + 22, wy + 44, "System preferences", 0xF8FAFC, fb, pitch);
    settings_draw_text(wx + 22, wy + 61, "Saved to SETTINGS.CFG", 0x94A3B8, fb, pitch);

    draw_setting_row(wx, wy, ww, wy + 91,
                     "Terminal line spacing", "Console density",
                     strata_settings.compact_terminal ? "Compact (14px)" : "Relaxed (18px)",
                     strata_settings.compact_terminal, 0x0284C7, 0xFFFFFF, fb, pitch);

    draw_radius_slider_row(wx, ww, wy + 129, strata_settings.corner_radius, fb, pitch);

    draw_setting_row(wx, wy, ww, wy + 167,
                     "Weather widget", "Live forecast sync",
                     "Refresh now", 0, 0x38BDF8, 0x38BDF8, fb, pitch);

    draw_setting_row(wx, wy, ww, wy + 205,
                     "Status hints", "Inline UI cues",
                     strata_settings.show_status_hints ? "Enabled" : "Hidden",
                     strata_settings.show_status_hints, 0x059669, 0xECFDF5, fb, pitch);

    draw_setting_row(wx, wy, ww, wy + 243,
                     "Factory defaults", "Restore standard values",
                     "Reset defaults", 0, 0x7E22CE, 0xE9D5FF, fb, pitch);
}

void settings_handle_click(int mx, int my) {
    if (!settings_win.visible || settings_win.minimized) return;

    int wx = settings_win.x;
    int wy = settings_win.y;
    int ww = settings_win.width;

    int card_x = wx + 12;
    int card_w = ww - 24;
    if (card_w < 216) card_w = 216;
    int pill_w = 136;
    if (pill_w > card_w - 130) pill_w = card_w - 130;
    if (pill_w < 92) pill_w = 92;
    int pill_x = card_x + card_w - pill_w - 8;

    if (mx >= pill_x && mx <= pill_x + pill_w && my >= wy + 90 && my <= wy + 114) {
        if (!session_has_role(STRATA_ROLE_ADMIN)) {
            session_deny("Changing terminal spacing requires admin");
            return;
        }
        strata_settings.compact_terminal = !strata_settings.compact_terminal;
        strata_settings_save();
        return;
    }

    /* Corner radius capped left/right (< / >) slider */
    if (my >= wy + 128 && my <= wy + 152) {
        int ctrl_w = 136;
        int ctrl_x = card_x + card_w - ctrl_w - 8;
        int btn_w = 22;
        if (mx >= ctrl_x && mx <= ctrl_x + btn_w) {
            if (!session_has_role(STRATA_ROLE_ADMIN)) {
                session_deny("Changing corner radius requires admin");
                return;
            }
            strata_settings.corner_radius = clamp_radius(strata_settings.corner_radius - 2);
            strata_settings_save();
            return;
        }
        if (mx >= ctrl_x + ctrl_w - btn_w && mx <= ctrl_x + ctrl_w) {
            if (!session_has_role(STRATA_ROLE_ADMIN)) {
                session_deny("Changing corner radius requires admin");
                return;
            }
            strata_settings.corner_radius = clamp_radius(strata_settings.corner_radius + 2);
            strata_settings_save();
            return;
        }
    }

    if (mx >= pill_x && mx <= pill_x + pill_w && my >= wy + 166 && my <= wy + 190) {
        query_weather_for_country("Canterbury");
        return;
    }

    if (mx >= pill_x && mx <= pill_x + pill_w && my >= wy + 204 && my <= wy + 228) {
        strata_settings.show_status_hints = !strata_settings.show_status_hints;
        strata_settings_save();
        return;
    }

    if (mx >= pill_x && mx <= pill_x + pill_w && my >= wy + 242 && my <= wy + 266) {
        if (!session_has_role(STRATA_ROLE_ADMIN)) {
            session_deny("Resetting settings requires admin");
            return;
        }
        apply_default_settings();
        strata_settings_save();
        return;
    }
}
