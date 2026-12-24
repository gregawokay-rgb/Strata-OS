#include <stdint.h>
#include "../include/vbe.h"
#include "../include/window.h"
#include "../include/terminal.h"

void gui_init(void) {
    vbe_init();
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();

    if (!fb) return;

    for (size_t i = 0; i < (size_t)1024u * 768u; i++) {
        fb[i] = 0xFF008080U;
    }

    for (int y = 738; y < 768; y++) {
        uint32_t *row = fb + ((size_t)y * 1024u);
        for (int x = 0; x < 1024; x++) {
            row[x] = 0xFFC0C0C0U;
        }
    }
}
