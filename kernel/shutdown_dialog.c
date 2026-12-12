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

static void dlg_draw_text(int x, int y, const char *str, uint32_t color, uint32_t *fb, uint32_t pitch) {
    if (!str) return;
    int cx = x;
    for (int i = 0; str[i] != '\0'; i++) {
        cx += vbe_draw_term_text(cx, y, str[i], color, fb, pitch, 0, 0, 1920, 1080);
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
    dlg_draw_text(DLG_X + 14, DLG_Y + 9, "Confirm shut down", 0xF8FAFC, fb, pitch);

    dlg_draw_text(DLG_X + 42, DLG_Y + 52, "Are you sure you want to shut down?", 0xE2E8F0, fb, pitch);

    dlg_fill_rect(YES_X, YES_Y, BTN_W, BTN_H, 0xDC2626, fb, pitch);
    dlg_draw_text(YES_X + 46, YES_Y + 10, "Yes", 0xFFFFFF, fb, pitch);

    dlg_fill_rect(NO_X, NO_Y, BTN_W, BTN_H, 0x334155, fb, pitch);
    dlg_draw_text(NO_X + 36, NO_Y + 10, "Cancel", 0xF8FAFC, fb, pitch);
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
