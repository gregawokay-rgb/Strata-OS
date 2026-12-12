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

static void draw_toggle_pill(int x, int y, int w, int h, int active, uint32_t *fb, uint32_t pitch) {
uint32_t bg = active ? 0x0EA5E9 : 0x334155;
for (int py = y; py < y + h; py++) {
    if (py < 0 || py >= 1080) continue;
    for (int px = x; px < x + w; px++) {
        if (px < 0 || px >= 1920) continue;
        uint8_t a = 255;
        if ((px == x || px == x + w - 1) && (py == y || py == y + h - 1)) a = 90;
        fb[py * pitch + px] = vbe_blend_pixel(bg, fb[py * pitch + px], a);
    }
}
}

void settings_draw(void) {
uint32_t *fb = vbe_get_framebuffer();
if (!fb || !settings_win.visible || settings_win.minimized) return;
uint32_t pitch = vbe_get_pitch();

int wx = settings_win.x;
int wy = settings_win.y;
int ww = settings_win.width;
int wh = settings_win.height;

for (int y = wy + 28; y < wy + wh - 2; y++) {
    for (int x = wx + 2; x < wx + ww - 2; x++) {
        if (x >= 0 && x < 1920 && y >= 0 && y < 1080) {
            fb[y * pitch + x] = 0x0F172A;
        }
    }
}

settings_draw_text(wx + 20, wy + 40, "System preferences", 0xF8FAFC, fb, pitch);
settings_draw_text(wx + 20, wy + 58, "Changes save automatically to SETTINGS.CFG.", 0x94A3B8, fb, pitch);

settings_draw_text(wx + 20, wy + 96, "Terminal line spacing", 0xE2E8F0, fb, pitch);
draw_toggle_pill(wx + 250, wy + 90, 144, 24, strata_settings.compact_terminal, fb, pitch);
settings_draw_text(wx + 264, wy + 96, strata_settings.compact_terminal ? "Compact (14px)" : "Relaxed (18px)", 0xFFFFFF, fb, pitch);

settings_draw_text(wx + 20, wy + 134, "Window corner radius", 0xE2E8F0, fb, pitch);
draw_toggle_pill(wx + 250, wy + 128, 144, 24, 1, fb, pitch);
const char *rad_label = "8px smooth";
if (strata_settings.corner_radius <= 4) rad_label = "4px crisp";
else if (strata_settings.corner_radius >= 12) rad_label = "12px soft";
settings_draw_text(wx + 264, wy + 134, rad_label, 0xFFFFFF, fb, pitch);

settings_draw_text(wx + 20, wy + 172, "Weather widget", 0xE2E8F0, fb, pitch);
draw_toggle_pill(wx + 250, wy + 166, 144, 24, 0, fb, pitch);
settings_draw_text(wx + 264, wy + 172, "Refresh now", 0x38BDF8, fb, pitch);
}

void settings_handle_click(int mx, int my) {
if (!settings_win.visible || settings_win.minimized) return;

int wx = settings_win.x;
int wy = settings_win.y;

if (mx >= wx + 250 && mx <= wx + 394 && my >= wy + 90 && my <= wy + 114) {
    if (!session_has_role(STRATA_ROLE_ADMIN)) {
        session_deny("Changing terminal spacing requires admin");
        return;
    }
    strata_settings.compact_terminal = !strata_settings.compact_terminal;
    strata_settings_save();
    return;
}

if (mx >= wx + 250 && mx <= wx + 394 && my >= wy + 128 && my <= wy + 152) {
    if (!session_has_role(STRATA_ROLE_ADMIN)) {
        session_deny("Changing corner radius requires admin");
        return;
    }
    if (strata_settings.corner_radius <= 4) strata_settings.corner_radius = 8;
    else if (strata_settings.corner_radius < 12) strata_settings.corner_radius = 12;
    else strata_settings.corner_radius = 4;
    strata_settings_save();
    return;
}

if (mx >= wx + 250 && mx <= wx + 394 && my >= wy + 166 && my <= wy + 190) {
    query_weather_for_country("Canterbury");
    return;
}
}
