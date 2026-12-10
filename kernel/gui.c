#include <stdint.h>
#include "../include/vbe.h"
#include "../include/window.h"
#include "../include/terminal.h"

void gui_init(void) {
    vbe_init();
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();

    if (!fb) return;

    for (int i = 0; i < 1024 * 768; i++) {
        fb[i] = 0xFF008080;
    }

    for (int y = 738; y < 768; y++) {
        for (int x = 0; x < 1024; x++) {
            fb[y * 1024 + x] = 0xFFC0C0C0;
        }
    }
}
