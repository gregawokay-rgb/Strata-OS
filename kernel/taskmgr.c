#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"

extern Window taskmgr_win;

static void tm_draw_string(int x, int y, const char *str, unsigned int color, uint32_t *fb, uint32_t pitch) {
    if (!str) return;
    int cx = x;
    for (int i = 0; str[i] != '\0'; i++) {
        cx += vbe_draw_term_text(cx, y, str[i], color, fb, pitch, 0, 0, 1920, 1080);
    }
}

void taskmanager_draw(void) {
    if (!taskmgr_win.visible) return;

    uint32_t *fb = vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int cx = taskmgr_win.x + 4;
    int cy = taskmgr_win.y + 28;
    int cw = taskmgr_win.width - 8;
    int ch = taskmgr_win.height - 32;

    for (int y = cy; y < cy + ch; y++) {
        for (int x = cx; x < cx + cw; x++) {
            if (x >= 0 && x < 1920 && y >= 0 && y < 1080) {
                fb[y * pitch + x] = 0xFFFFFF;
            }
        }
    }

    tm_draw_string(cx + 8, cy + 8, "Applications", 0x000080, fb, pitch);
    tm_draw_string(cx + 120, cy + 8, "Processes", 0x000000, fb, pitch);
    tm_draw_string(cx + 210, cy + 8, "Performance", 0x000000, fb, pitch);

    tm_draw_string(cx + 8, cy + 32, "Image name        PID   CPU%   Mem usage", 0x000000, fb, pitch);

    for (int x = cx + 4; x < cx + cw - 4; x++) {
        if (x >= 0 && x < 1920 && (cy + 48) >= 0 && (cy + 48) < 1080) {
            fb[(cy + 48) * pitch + x] = 0x808080;
        }
    }

    tm_draw_string(cx + 8, cy + 56,  "System idle      00    78%      24 KB", 0x000000, fb, pitch);
    tm_draw_string(cx + 8, cy + 76,  "kernel.elf       01    14%    2048 KB", 0x000000, fb, pitch);
    tm_draw_string(cx + 8, cy + 96,  "terminal.exe     02     3%    1024 KB", 0x000000, fb, pitch);
    tm_draw_string(cx + 8, cy + 116, "taskmgr.exe      03     2%     512 KB", 0x000000, fb, pitch);
    tm_draw_string(cx + 8, cy + 136, "notepad.exe      04     1%     768 KB", 0x000000, fb, pitch);
    tm_draw_string(cx + 8, cy + 156, "explorer.exe     05     2%    1536 KB", 0x000000, fb, pitch);
}
