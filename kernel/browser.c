#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"

Window browser_win;
static int browser_initialized = 0;

void browser_init(void) {
    if (!browser_initialized) {
        window_create(&browser_win, 200, 150, 600, 400, "STRATA BROWSER - HTTP://10.0.2.2");
        browser_win.visible = 0;
        browser_win.minimized = 0;
        browser_initialized = 1;
    }
}

void browser_render_content(void) {
    if (!browser_win.visible || browser_win.minimized) return;

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = browser_win.x;
    int wy = browser_win.y;
    int ww = browser_win.width;
    int wh = browser_win.height;

    // Fill browser client area with white background (1920x1080)
    for (int py = wy + 28; py < wy + wh - 4; py++) {
        for (int px = wx + 4; px < wx + ww - 4; px++) {
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                fb[py * pitch + px] = 0xFFFFFF;
            }
        }
    }
}

void browser_handle_input(char c) {
    (void)c;
}

void browser_handle_click(int x, int y) {
    (void)x;
    (void)y;
}
