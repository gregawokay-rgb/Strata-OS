#include <stdint.h>
#include <stddef.h>
#include "../include/background.h"
#include "../include/vbe.h"

extern void disk_read_sector(unsigned int lba, unsigned char *buffer);
extern void *memcpy(void *dst, const void *src, size_t n);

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
    if (bg_loaded_lba == start_lba && bg_has_pixels) {
        return 1;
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

    for (size_t i = 0; i < (size_t)1920u * 1080u; i++) {
        uint32_t px = bg_stage[i];
        uint32_t rgb = px & 0x00FFFFFFU;
        if (rgb != 0) {
            bg_has_pixels = 1;
            if ((px & 0xFF000000U) == 0) {
                bg_stage[i] = 0xFF000000U | rgb;
            }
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

    int has_pixels = bg_stage_load_lba(8192u);
    if (!has_pixels) {
        for (int y = 0; y < 1080; y++) {
            uint32_t r = (uint32_t)(12 + (y * 18) / 1080);
            uint32_t g = (uint32_t)(20 + (y * 36) / 1080);
            uint32_t b = (uint32_t)(42 + (y * 54) / 1080);
            uint32_t col = 0xFF000000U | (r << 16) | (g << 8) | b;
            uint32_t *dst_row = fb + ((size_t)y * pitch);
            for (int x = 0; x < 1920; x++) {
                dst_row[x] = col;
            }
        }
        return;
    }

    if (pitch == 1920u && (((uintptr_t)fb & 7u) == 0u) && (((uintptr_t)bg_stage & 7u) == 0u)) {
        uint64_t *d64 = (uint64_t *)fb;
        const uint64_t *s64 = (const uint64_t *)bg_stage;
        const size_t qwords = ((size_t)1920u * 1080u * sizeof(uint32_t)) / sizeof(uint64_t);
        for (size_t i = 0; i < qwords; i++) {
            d64[i] = s64[i];
        }
    } else if (pitch == 1920u) {
        memcpy((void *)fb, (const void *)bg_stage, (size_t)1920u * 1080u * sizeof(uint32_t));
    } else {
        for (int y = 0; y < 1080; y++) {
            uint32_t *dst = &fb[(size_t)y * pitch];
            const uint32_t *row_src = &bg_stage[(size_t)y * 1920];
            if ((((uintptr_t)dst & 7u) == 0u) && (((uintptr_t)row_src & 7u) == 0u)) {
                uint64_t *d64 = (uint64_t *)dst;
                const uint64_t *s64 = (const uint64_t *)row_src;
                for (size_t k = 0; k < 960u; k++) {
                    d64[k] = s64[k];
                }
            } else {
                memcpy((void *)dst, (const void *)row_src, (size_t)1920u * sizeof(uint32_t));
            }
        }
    }
}
