#include "../include/vbe.h"
#include "../include/ttf_font_data.h"
#include "../include/ttf_term_data.h"

void *memcpy(void *dest, const void *src, size_t n) {
    uint8_t *d8 = (uint8_t *)dest;
    const uint8_t *s8 = (const uint8_t *)src;
    while (n > 0 && (((uintptr_t)d8 & 7u) != 0 || ((uintptr_t)s8 & 7u) != 0)) {
        *d8++ = *s8++;
        n--;
    }
    uint64_t *d64 = (uint64_t *)d8;
    const uint64_t *s64 = (const uint64_t *)s8;
    while (n >= 8) {
        *d64++ = *s64++;
        n -= 8;
    }
    d8 = (uint8_t *)d64;
    s8 = (const uint8_t *)s64;
    while (n-- > 0) {
        *d8++ = *s8++;
    }
    return dest;
}

static volatile uint32_t *hardware_fb = (volatile uint32_t *)0xE0000000;
static uint32_t back_buffer[1920 * 1080];
void vbe_init(void) {
    uint64_t *p64 = (uint64_t *)back_buffer;
    size_t count64 = sizeof(back_buffer) / sizeof(uint64_t);
    for (size_t i = 0; i < count64; i++) {
        p64[i] = 0;
    }
}

void vbe_set_framebuffer(unsigned int addr) {
    if (addr != 0 && addr != 0xFFFFFFFF) {
        hardware_fb = (volatile uint32_t *)(uintptr_t)addr;
    }
}

uint32_t *vbe_get_framebuffer(void) {
    return (uint32_t *)back_buffer;
}

void vbe_set_pitch(uint32_t pitch) {
    (void)pitch;
}

uint32_t vbe_get_pitch(void) {
    return 1920;
}

void vbe_copy_rect(int x, int y, int w, int h) {
    if (!hardware_fb || w <= 0 || h <= 0) return;

    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > 1920 ? 1920 : (x + w);
    int y1 = y + h > 1080 ? 1080 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;

    size_t pitch = (size_t)vbe_get_pitch();
    size_t span = (size_t)(x1 - x0);

    for (int py = y0; py < y1; py++) {
        const uint32_t *src_row = &back_buffer[(size_t)py * pitch + (size_t)x0];
        volatile uint32_t *dst_row = &hardware_fb[(size_t)py * pitch + (size_t)x0];
        size_t i = 0;
        if ((((uintptr_t)dst_row & 7u) == 0u) && (((uintptr_t)src_row & 7u) == 0u)) {
            volatile uint64_t *dst64 = (volatile uint64_t *)dst_row;
            const uint64_t *src64 = (const uint64_t *)src_row;
            size_t pairs = span / 2;
            for (size_t k = 0; k < pairs; k++) {
                dst64[k] = src64[k];
            }
            i = pairs * 2;
        }
        for (; i < span; i++) {
            dst_row[i] = src_row[i];
        }
    }
}


static int vbe_dirty_y0 = 1080;
static int vbe_dirty_y1 = 0;

void vbe_mark_dirty(int x, int y, int w, int h) {
    (void)x;
    (void)w;
    if (w <= 0 || h <= 0) return;
    int y0 = y < 0 ? 0 : y;
    int y1 = (y + h) > 1080 ? 1080 : (y + h);
    if (y0 >= y1) return;
    if (y0 < vbe_dirty_y0) vbe_dirty_y0 = y0;
    if (y1 > vbe_dirty_y1) vbe_dirty_y1 = y1;
}

void vbe_swap_dirty(void) {
    if (!hardware_fb) return;
    if (vbe_dirty_y0 >= vbe_dirty_y1) return;
    vbe_copy_rect(0, vbe_dirty_y0, 1920, vbe_dirty_y1 - vbe_dirty_y0);
    vbe_dirty_y0 = 1080;
    vbe_dirty_y1 = 0;
}

void vbe_swap_buffers(void) {
    if (!hardware_fb) return;

    uintptr_t dst_addr = (uintptr_t)hardware_fb;
    uintptr_t src_addr = (uintptr_t)back_buffer;
    size_t total_bytes = sizeof(back_buffer);

    if ((dst_addr & 7u) == 0u && (src_addr & 7u) == 0u) {
        volatile uint64_t *dst64 = (volatile uint64_t *)dst_addr;
        const uint64_t *src64 = (const uint64_t *)src_addr;
        size_t qwords = total_bytes / sizeof(uint64_t);
        for (size_t i = 0; i < qwords; i++) {
            dst64[i] = src64[i];
        }

        size_t rem = total_bytes % sizeof(uint64_t);
        volatile uint8_t *dst8 = (volatile uint8_t *)(dst64 + qwords);
        const uint8_t *src8 = (const uint8_t *)(src64 + qwords);
        for (size_t i = 0; i < rem; i++) {
            dst8[i] = src8[i];
        }
        return;
    }

    memcpy((void *)hardware_fb, (const void *)back_buffer, total_bytes);
}

uint32_t vbe_blend_pixel(uint32_t fg, uint32_t bg, uint8_t alpha) {
    if (alpha == 0) return bg;
    if (alpha == 255) return 0xFF000000U | (fg & 0x00FFFFFFU);

    uint32_t inv = 255U - (uint32_t)alpha;
    uint32_t fg_r = (fg >> 16) & 0xFFU;
    uint32_t fg_g = (fg >> 8) & 0xFFU;
    uint32_t fg_b = fg & 0xFFU;

    uint32_t bg_r = (bg >> 16) & 0xFFU;
    uint32_t bg_g = (bg >> 8) & 0xFFU;
    uint32_t bg_b = bg & 0xFFU;

    uint32_t pr = fg_r * (uint32_t)alpha + bg_r * inv;
    uint32_t pg = fg_g * (uint32_t)alpha + bg_g * inv;
    uint32_t pb = fg_b * (uint32_t)alpha + bg_b * inv;
    uint32_t r = (pr + 1U + (pr >> 8)) >> 8;
    uint32_t g = (pg + 1U + (pg >> 8)) >> 8;
    uint32_t b = (pb + 1U + (pb >> 8)) >> 8;

    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

static uint8_t sharpen_alpha(uint8_t a) {
    if (a < 28) return 0;
    uint32_t v = (uint32_t)a;
    uint32_t crisp = (v * 285U) / 255U;
    if (crisp > 255U) crisp = 255U;
    return (uint8_t)crisp;
}

static int ttf_glyph_advance(unsigned char uc, int scale) {
    if (scale < 1) scale = 1;
    if (scale > 3) scale = 3;

    static int adv_cache[128][4];
    static uint8_t adv_ready[128][4];
    if (uc < 128 && adv_ready[uc][scale]) {
        return adv_cache[uc][scale];
    }

    int adv = 0;
    if (uc < 32 || uc > 126) {
        adv = 8 * scale;
    } else if (uc == ' ') {
        adv = 5 * scale;
    } else {
        int idx = (int)uc - 32;
        int max_col = -1;
        for (int r = 0; r < TTF_GLYPH_H; r++) {
            for (int c = 0; c < TTF_GLYPH_W; c++) {
                if (ttf_alpha_table[idx][r][c] >= 28 && c > max_col) {
                    max_col = c;
                }
            }
        }
        adv = (max_col < 0) ? (6 * scale) : ((max_col + 3) * scale);
    }

    if (uc < 128) {
        adv_cache[uc][scale] = adv;
        adv_ready[uc][scale] = 1;
    }
    return adv;
}

int vbe_measure_smooth_string(const char *str, int scale) {
    if (!str) return 0;
    if (scale < 1) scale = 1;
    if (scale > 3) scale = 3;

    int width = 0;
    for (int i = 0; str[i] != '\0'; i++) {
        width += ttf_glyph_advance((unsigned char)str[i], scale);
    }
    return width;
}

int vbe_draw_smooth_text(
    int cx, int cy,
    char c,
    int scale,
    uint32_t fg,
    uint32_t *fb,
    uint32_t pitch,
    int clip_x1, int clip_y1,
    int clip_x2, int clip_y2
) {
    if (!fb) return 8 * scale;
    if (scale < 1) scale = 1;
    if (scale > 3) scale = 3;

    if (clip_x1 < 0) clip_x1 = 0;
    if (clip_y1 < 0) clip_y1 = 0;
    if (clip_x2 > 1920) clip_x2 = 1920;
    if (clip_y2 > 1080) clip_y2 = 1080;

      unsigned char uc = (unsigned char)c;
      if (uc >= 32 && uc <= 126) {
          int idx = (int)uc - 32;
          for (int row = 0; row < TTF_GLYPH_H; row++) {
              int y0 = cy + row * scale;
              if (y0 >= clip_y2 || y0 + scale <= clip_y1) continue;
              int sy_start = (y0 < clip_y1) ? (clip_y1 - y0) : 0;
              int sy_end = (y0 + scale > clip_y2) ? (clip_y2 - y0) : scale;

              for (int col = 0; col < TTF_GLYPH_W; col++) {
                  uint8_t alpha = sharpen_alpha(ttf_alpha_table[idx][row][col]);
                  if (alpha == 0) continue;

                  int x0 = cx + col * scale;
                  if (x0 >= clip_x2 || x0 + scale <= clip_x1) continue;
                  int sx_start = (x0 < clip_x1) ? (clip_x1 - x0) : 0;
                  int sx_end = (x0 + scale > clip_x2) ? (clip_x2 - x0) : scale;

                  for (int sy = sy_start; sy < sy_end; sy++) {
                      uint32_t *dst_row = &fb[(size_t)(y0 + sy) * pitch];
                      for (int sx = sx_start; sx < sx_end; sx++) {
                          int px = x0 + sx;
                          dst_row[px] = vbe_blend_pixel(fg, dst_row[px], alpha);
                      }
                  }
              }
          }
          return ttf_glyph_advance(uc, scale);
      }

      return 6 * scale;
}

int vbe_draw_smooth_string(
    int cx, int cy,
    const char *str,
    int scale,
    uint32_t fg,
    uint32_t *fb,
    uint32_t pitch,
    int clip_x1, int clip_y1,
    int clip_x2, int clip_y2
) {
    if (!str || !fb) return 0;
    int cur_x = cx;
    for (int i = 0; str[i] != '\0'; i++) {
        if (cur_x >= clip_x2) break;
        cur_x += vbe_draw_smooth_text(cur_x, cy, str[i], scale, fg, fb, pitch, clip_x1, clip_y1, clip_x2, clip_y2);
    }
    return cur_x - cx;
}

int vbe_draw_term_text(
    int cx, int cy,
    char c,
    uint32_t fg,
    uint32_t *fb,
    uint32_t pitch,
    int clip_x1, int clip_y1,
    int clip_x2, int clip_y2
) {
    if (!fb) return 7;
    if (clip_x1 < 0) clip_x1 = 0;
    if (clip_y1 < 0) clip_y1 = 0;
    if (clip_x2 > 1920) clip_x2 = 1920;
    if (clip_y2 > 1080) clip_y2 = 1080;

    unsigned char uc = (unsigned char)c;
    if (uc == ' ') return 4;
    if (uc >= 32 && uc <= 126) {
        int idx = (int)uc - 32;
        int max_col = -1;
        uint32_t solid_fg = 0xFF000000U | (fg & 0x00FFFFFFU);
        for (int row = 0; row < TTF_TERM_GLYPH_H; row++) {
            int py = cy + row;
            if (py < clip_y1 || py >= clip_y2) continue;
            uint32_t *dst_row = fb + (uint32_t)py * pitch;

            for (int col = 0; col < TTF_TERM_GLYPH_W; col++) {
                uint8_t alpha = sharpen_alpha(ttf_term_alpha_table[idx][row][col]);
                if (alpha == 0) continue;
                if (col > max_col) max_col = col;

                int px = cx + col;
                if (px < clip_x1 || px >= clip_x2) continue;

                uint32_t *dst = &dst_row[(uint32_t)px];
                if (alpha >= 250U) {
                    *dst = solid_fg;
                } else {
                    *dst = vbe_blend_pixel(fg, *dst, alpha);
                }
            }
        }
        return (max_col < 0) ? 5 : (max_col + 3);
    }
    return 5;
}
