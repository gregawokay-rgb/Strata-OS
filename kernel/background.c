#include <stdint.h>
#include <stddef.h>
#include "../include/background.h"
#include "../include/vbe.h"

extern void disk_read_sector(unsigned int lba, unsigned char *buffer);

static uint32_t bg_stage[1920 * 1080];
static unsigned int bg_loaded_lba = 0xFFFFFFFFU;
static int bg_has_pixels = 0;

uint32_t *bg_stage_buffer(void) {
    return bg_stage;
}

void bg_stage_reset(void) {
    bg_loaded_lba = 0xFFFFFFFFU;
    bg_has_pixels = 0;
}

int bg_stage_load_lba(unsigned int start_lba) {
    if (bg_loaded_lba == start_lba) {
        return bg_has_pixels;
    }

    unsigned char *ptr = (unsigned char *)bg_stage;
    const size_t total_bytes = sizeof(bg_stage);
    const unsigned int sectors = (unsigned int)((total_bytes + 511u) / 512u);

    bg_has_pixels = 0;
    for (unsigned int i = 0; i < sectors; i++) {
        unsigned char sec_buf[512];
        disk_read_sector(start_lba + i, sec_buf);
        size_t offset = (size_t)i * 512u;
        size_t chunk = total_bytes - offset;
        if (chunk > 512u) chunk = 512u;
        for (size_t b = 0; b < chunk; b++) {
            ptr[offset + b] = sec_buf[b];
        }
    }

    for (size_t i = 0; i < (size_t)1920 * 1080; i++) {
        uint32_t px = bg_stage[i];
        if ((px & 0x00FFFFFFU) != 0) {
            bg_has_pixels = 1;
        }
        if ((px & 0xFF000000U) == 0 && (px & 0x00FFFFFFU) != 0) {
            bg_stage[i] = 0xFF000000U | (px & 0x00FFFFFFU);
        }
    }

    if (bg_has_pixels) {
        bg_loaded_lba = start_lba;
    } else {
        bg_loaded_lba = 0xFFFFFFFFU;
    }
    return bg_has_pixels;
}

void render_linux_wallpaper(void) {
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    static int bg_loaded = 0;
    static int has_pixels = 0;
    if (!bg_loaded) {
        has_pixels = bg_stage_load_lba(8192u);
        bg_loaded = 1;
    }
    if (!has_pixels) {
        for (int y = 0; y < 1080; y++) {
            uint32_t r = (uint32_t)(12 + (y * 18) / 1080);
            uint32_t g = (uint32_t)(20 + (y * 36) / 1080);
            uint32_t b = (uint32_t)(42 + (y * 54) / 1080);
            uint32_t col = 0xFF000000U | (r << 16) | (g << 8) | b;
            for (int x = 0; x < 1920; x++) {
                fb[(size_t)y * pitch + (size_t)x] = col;
            }
        }
        return;
    }

    if (pitch == 1920u) {
        memcpy((void *)fb, (const void *)bg_stage, (size_t)1920u * 1080u * sizeof(uint32_t));
    } else {
        for (int y = 0; y < 1080; y++) {
            uint32_t *dst = &fb[(size_t)y * pitch];
            const uint32_t *row_src = &bg_stage[(size_t)y * 1920];
            memcpy((void *)dst, (const void *)row_src, (size_t)1920u * sizeof(uint32_t));
        }
    }
}
