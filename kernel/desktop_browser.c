#include <stdint.h>
#include "../include/window.h"

extern Window browser_win;
extern uintptr_t *vbe_get_framebuffer(void);

// Draw browser desktop icon (Placeholder / Globe icon)
void draw_browser_desktop_icon(int x, int y) {
    uintptr_t *fb = vbe_get_framebuffer();
    if (!fb) return;

    for (int dy = 0; dy < 32; dy++) {
        for (int dx = 0; dx < 32; dx++) {
            int px = x + dx;
            int py = y + dy;
            if (px < 0 || px >= 1024 || py < 0 || py >= 768) continue;

            unsigned int c = 0x1F2937; // Dark background frame
            int draw = 0;

            // Simple globe/browser icon shape placeholder
            if (dx >= 2 && dx <= 29 && dy >= 2 && dy <= 27) {
                draw = 1;
                if (dx == 2 || dx == 29 || dy == 2 || dy == 27) {
                    c = 0x38BDF8; // Border ring
                } else {
                    c = 0x0284C7; // Inner blue fill
                }
            }

            if (draw) {
                fb[py * 1024 + px] = c;
            }
        }
    }
}

// Handle desktop click to launch browser when double-clicked or clicked on its icon
void desktop_browser_click_handler(int mx, int my) {
    // Desktop icon position: X: 40, Y: 140 (Example coordinate)
    if (mx >= 40 && mx <= 72 && my >= 140 && my <= 172) {
        browser_win.visible = 1;
        browser_win.minimized = 0;
    }
}
