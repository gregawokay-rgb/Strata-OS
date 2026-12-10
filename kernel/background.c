#include <stdint.h>
#include <stddef.h>
#include "../include/background.h"
#include "../include/vbe.h"

extern void disk_read_sector(unsigned int lba, unsigned char *buffer);

static uint32_t wallpaper_cache[1920 * 1080];
static int wallpaper_loaded = 0;

void render_linux_wallpaper(void) {
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    if (!wallpaper_loaded) {
        // Read 16,192 sectors (~8.29 MB) sector-by-sector from LBA 8192
        // to load the 1920x1080 wallpaper into memory.
        unsigned char *ptr = (unsigned char *)wallpaper_cache;
        for (int i = 0; i < 16192; i++) {
            disk_read_sector(8192 + i, ptr + (i * 512));
        }
        wallpaper_loaded = 1;
    }

    // Blit row-by-row respecting the 1920x1080 VBE pitch stride
    for (int y = 0; y < 1080; y++) {
        __builtin_memcpy(&fb[y * pitch], &wallpaper_cache[y * 1920], 1920 * sizeof(uint32_t));
    }
}
