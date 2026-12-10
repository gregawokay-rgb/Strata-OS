#include <stdint.h>
#include "../include/vbe.h"

extern void acpi_poweroff(void);

static int dialog_open = 0;

static const int DLG_W = 420;
static const int DLG_H = 150;
static const int DLG_X = (1920 - 420) / 2;
static const int DLG_Y = (1080 - 150) / 2;

static const int YES_X = ((1920 - 420) / 2) + 60;
static const int YES_Y = ((1080 - 150) / 2) + 92;
static const int BTN_W = 120;
static const int BTN_H = 34;

static const int NO_X  = ((1920 - 420) / 2) + 240;
static const int NO_Y  = ((1080 - 150) / 2) + 92;

void shutdown_dialog_open(void) {
    dialog_open = 1;
}

void shutdown_dialog_close(void) {
    dialog_open = 0;
}

int shutdown_dialog_is_open(void) {
    return dialog_open;
}

static void dlg_draw_char(int cx, int cy, char c, uint32_t color, uint32_t *fb, uint32_t pitch) {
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
        ['?'] = {0x3C, 0x42, 0x04, 0x08, 0x08, 0x00, 0x08, 0x00},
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

static void dlg_draw_text(int x, int y, const char *str, uint32_t color, uint32_t *fb, uint32_t pitch) {
    for (int i = 0; str[i] != '\0'; i++) {
        dlg_draw_char(x + (i * 8), y, str[i], color, fb, pitch);
    }
}

static void dlg_fill_rect(int rx, int ry, int rw, int rh, uint32_t color, uint32_t *fb, uint32_t pitch) {
    for (int y = ry; y < ry + rh; y++) {
        for (int x = rx; x < rx + rw; x++) {
            if (x >= 0 && x < 1920 && y >= 0 && y < 1080) {
                fb[y * pitch + x] = color;
            }
        }
    }
}

void shutdown_dialog_draw(void) {
    if (!dialog_open) return;

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    dlg_fill_rect(DLG_X, DLG_Y, DLG_W, DLG_H, 0x0F172A, fb, pitch);
    dlg_fill_rect(DLG_X, DLG_Y, DLG_W, 2, 0x38BDF8, fb, pitch);
    dlg_fill_rect(DLG_X, DLG_Y + DLG_H - 2, DLG_W, 2, 0x38BDF8, fb, pitch);
    dlg_fill_rect(DLG_X, DLG_Y, 2, DLG_H, 0x38BDF8, fb, pitch);
    dlg_fill_rect(DLG_X + DLG_W - 2, DLG_Y, 2, DLG_H, 0x38BDF8, fb, pitch);

    dlg_fill_rect(DLG_X + 2, DLG_Y + 2, DLG_W - 4, 26, 0x1E293B, fb, pitch);
    dlg_draw_text(DLG_X + 14, DLG_Y + 11, "CONFIRM SHUT DOWN", 0xF8FAFC, fb, pitch);

    dlg_draw_text(DLG_X + 42, DLG_Y + 52, "ARE YOU SURE YOU WANT TO SHUT DOWN?", 0xE2E8F0, fb, pitch);

    dlg_fill_rect(YES_X, YES_Y, BTN_W, BTN_H, 0xDC2626, fb, pitch);
    dlg_draw_text(YES_X + 48, YES_Y + 13, "YES", 0xFFFFFF, fb, pitch);

    dlg_fill_rect(NO_X, NO_Y, BTN_W, BTN_H, 0x334155, fb, pitch);
    dlg_draw_text(NO_X + 36, NO_Y + 13, "CANCEL", 0xF8FAFC, fb, pitch);
}

void shutdown_dialog_handle_click(int mx, int my) {
    if (!dialog_open) return;

    if (mx >= YES_X && mx < YES_X + BTN_W && my >= YES_Y && my < YES_Y + BTN_H) {
        dialog_open = 0;
        acpi_poweroff();
        return;
    }

    if (mx >= NO_X && mx < NO_X + BTN_W && my >= NO_Y && my < NO_Y + BTN_H) {
        dialog_open = 0;
        return;
    }
}
