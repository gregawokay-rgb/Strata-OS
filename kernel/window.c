#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/strata_settings.h"
#include <stdint.h>
#include <string.h>

static int clamp_win_w(int w) {
    if (w < 240) return 240;
    if (w > 1840) return 1840;
    return w;
}

static int clamp_win_h(int h) {
    if (h < 160) return 160;
    if (h > 996) return 996;
    return h;
}

void window_create(Window *win, int x, int y, int width, int height, const char *title) {
    win->width = clamp_win_w(width);
    win->height = clamp_win_h(height);
    win->x = x < 0 ? 0 : x;
    win->y = y < 28 ? 28 : y;

    int i = 0;
    while (title && title[i] != '\0' && i < 31) {
        win->title[i] = title[i];
        i++;
    }
    win->title[i] = '\0';

    win->visible = 0;
    win->minimized = 0;
    win->maximized = 0;
    win->active = 0;
    win->dragging = 0;
    win->drag_off_x = 0;
    win->drag_off_y = 0;
    win->hover_btn = WIN_HIT_NONE;
    win->pressed_btn = WIN_HIT_NONE;
    win->prev_x = x;
    win->prev_y = y;
    win->prev_w = width;
    win->prev_h = height;
}

static int isqrt_u32(uint32_t v) {
    uint32_t res = 0;
    uint32_t bit = 1U << 30;
    while (bit > v) bit >>= 2;
    while (bit != 0) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return (int)res;
}

#define MAX_CORNER_R 32
static int lut_radius = -1;
static uint8_t corner_lut[MAX_CORNER_R + 1][MAX_CORNER_R + 1];

static void ensure_corner_lut(int radius) {
    if (radius < 1) radius = 1;
    if (radius > MAX_CORNER_R) radius = MAX_CORNER_R;
    if (lut_radius == radius) return;

    for (int dy = 0; dy <= radius; dy++) {
        for (int dx = 0; dx <= radius; dx++) {
            if (dx == 0 && dy == 0) {
                corner_lut[dy][dx] = 200;
                continue;
            }
            int dist = isqrt_u32((uint32_t)(dx * dx + dy * dy));
            int delta16 = (dist - radius) * 16;
            if (delta16 <= -12) {
                corner_lut[dy][dx] = 200;
            } else if (delta16 >= 12) {
                corner_lut[dy][dx] = 0;
            } else {
                int cov = ((12 - delta16) * 200) / 24;
                if (cov < 0) cov = 0;
                if (cov > 200) cov = 200;
                corner_lut[dy][dx] = (uint8_t)cov;
            }
        }
    }
    lut_radius = radius;
}

static uint8_t rounded_rect_coverage(int x, int y, int w, int h, int radius) {
    if (x < 0 || x >= w || y < 0 || y >= h) return 0;
    if (radius <= 0 || w <= 2 || h <= 2) return 200;

    int r = radius;
    if (r > MAX_CORNER_R) r = MAX_CORNER_R;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) return 200;

    int dx = 0;
    if (x < r) dx = r - x;
    else if (x >= w - r) dx = x - (w - 1 - r);

    int dy = 0;
    if (y < r) dy = r - y;
    else if (y >= h - r) dy = y - (h - 1 - r);

    if (dx == 0 || dy == 0) return 200;

    ensure_corner_lut(r);
    if (dx > r) dx = r;
    if (dy > r) dy = r;
    return corner_lut[dy][dx];
}

static int control_button_at(const Window *win, int x, int y, int ww, uint32_t *out_color, uint8_t *out_alpha) {
    if (y < 8 || y > 23) return 0;

    int bx0 = -1;
    uint32_t base_col = 0;
    int btn_id = WIN_HIT_NONE;

    if (x >= ww - 25 && x <= ww - 9) {
        bx0 = ww - 24;
        btn_id = WIN_HIT_CLOSE;
        base_col = (win && win->hover_btn == WIN_HIT_CLOSE) ? 0xFDA4AF : 0xFB7185;
    } else if (x >= ww - 43 && x <= ww - 27) {
        bx0 = ww - 42;
        btn_id = WIN_HIT_MAXIMIZE;
        base_col = (win && win->hover_btn == WIN_HIT_MAXIMIZE) ? 0xFDE68A : 0xFBBF24;
    } else if (x >= ww - 61 && x <= ww - 45) {
        bx0 = ww - 60;
        btn_id = WIN_HIT_MINIMIZE;
        base_col = (win && win->hover_btn == WIN_HIT_MINIMIZE) ? 0x7DD3FC : 0x60A5FA;
    } else {
        return 0;
    }

    uint8_t cov = rounded_rect_coverage(x - bx0, y - 9, 15, 14, 6);
    if (cov == 0) return 0;

    *out_color = base_col;
    if (win && (win->hover_btn == btn_id || win->pressed_btn == btn_id)) {
        *out_alpha = 200;
    } else {
        *out_alpha = cov;
    }
    return 1;
}

static void draw_button_glyphs(const Window *win, uint32_t *fb, uint32_t pitch) {
    int wx = win->x;
    int wy = win->y;
    int ww = win->width;
    uint32_t glyph_col = 0xFF0F172AU;

    int min_x = wx + (ww - 60) + 4;
    int min_y = wy + 16;
    for (int dx = 0; dx < 7; dx++) {
        int px = min_x + dx;
        if (px >= 0 && px < 1920 && min_y >= 0 && min_y < 1080) {
            fb[(size_t)min_y * pitch + (size_t)px] = glyph_col;
        }
    }

    int max_x0 = wx + (ww - 42) + 4;
    int max_y0 = wy + 12;
    for (int d = 0; d < 7; d++) {
        int top_y = max_y0;
        int bot_y = max_y0 + 6;
        int lft_x = max_x0;
        int rgt_x = max_x0 + 6;
        int px = max_x0 + d;
        if (px >= 0 && px < 1920) {
            if (top_y >= 0 && top_y < 1080) fb[(size_t)top_y * pitch + (size_t)px] = glyph_col;
            if (bot_y >= 0 && bot_y < 1080) fb[(size_t)bot_y * pitch + (size_t)px] = glyph_col;
        }
        int py = max_y0 + d;
        if (py >= 0 && py < 1080) {
            if (lft_x >= 0 && lft_x < 1920) fb[(size_t)py * pitch + (size_t)lft_x] = glyph_col;
            if (rgt_x >= 0 && rgt_x < 1920) fb[(size_t)py * pitch + (size_t)rgt_x] = glyph_col;
        }
    }

    int cls_x0 = wx + (ww - 24) + 4;
    int cls_y0 = wy + 12;
    for (int d = 0; d < 7; d++) {
        int px1 = cls_x0 + d;
        int py1 = cls_y0 + d;
        int px2 = cls_x0 + 6 - d;
        int py2 = cls_y0 + d;
        if (px1 >= 0 && px1 < 1920 && py1 >= 0 && py1 < 1080) {
            fb[(size_t)py1 * pitch + (size_t)px1] = glyph_col;
        }
        if (px2 >= 0 && px2 < 1920 && py2 >= 0 && py2 < 1080) {
            fb[(size_t)py2 * pitch + (size_t)px2] = glyph_col;
        }
    }
}

int window_hit_test(const Window *win, int px, int py) {
    if (!win || !win->visible || win->minimized) return WIN_HIT_NONE;
    if (px < win->x || px >= win->x + win->width || py < win->y || py >= win->y + win->height) {
        return WIN_HIT_NONE;
    }

    int lx = px - win->x;
    int ly = py - win->y;

    if (ly >= 0 && ly < WIN_TITLEBAR_HEIGHT) {
        if (ly >= 8 && ly <= 23) {
            if (lx >= win->width - 25 && lx <= win->width - 9) return WIN_HIT_CLOSE;
            if (lx >= win->width - 43 && lx <= win->width - 27) return WIN_HIT_MAXIMIZE;
            if (lx >= win->width - 61 && lx <= win->width - 45) return WIN_HIT_MINIMIZE;
        }
        return WIN_HIT_TITLEBAR;
    }

    return WIN_HIT_NONE;
}

void window_begin_drag(Window *win, int px, int py) {
    if (!win || win->maximized) return;
    win->dragging = 1;
    win->drag_off_x = px - win->x;
    win->drag_off_y = py - win->y;
}

void window_update_drag(Window *win, int px, int py, int screen_w, int screen_h, int top_bound, int bottom_bound) {
    if (!win || !win->dragging || win->maximized) return;

    int nx = px - win->drag_off_x;
    int ny = py - win->drag_off_y;

    if (nx < 0) nx = 0;
    if (nx + win->width > screen_w) nx = screen_w - win->width;
    if (nx < 0) nx = 0;

    if (ny < top_bound) ny = top_bound;
    if (ny + win->height > screen_h - bottom_bound) ny = (screen_h - bottom_bound) - win->height;
    if (ny < top_bound) ny = top_bound;

    win->x = nx;
    win->y = ny;
}

void window_end_drag(Window *win) {
    if (!win) return;
    win->dragging = 0;
}

void window_toggle_maximize(Window *win, int screen_w, int usable_h) {
    if (!win) return;
    if (!win->maximized) {
        win->prev_x = win->x;
        win->prev_y = win->y;
        win->prev_w = win->width;
        win->prev_h = win->height;
        win->x = 40;
        win->y = 32;
        win->width = clamp_win_w(screen_w - 80);
        win->height = clamp_win_h(usable_h > 36 ? usable_h - 36 : usable_h);
        win->maximized = 1;
        win->dragging = 0;
    } else {
        win->x = win->prev_x;
        win->y = win->prev_y;
        win->width = win->prev_w;
        win->height = win->prev_h;
        win->maximized = 0;
    }
}

static void plot_icon_px(uint32_t *fb, uint32_t pitch, int x, int y, uint32_t col, uint8_t alpha) {
    if (!fb || x < 0 || x >= 1920 || y < 0 || y >= 1080) return;
    fb[(size_t)y * pitch + (size_t)x] = vbe_blend_pixel(col, fb[(size_t)y * pitch + (size_t)x], alpha);
}

static void fill_icon_rect(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h, uint32_t col, uint8_t alpha) {
    for (int dy = 0; dy < h; dy++) {
        for (int dx = 0; dx < w; dx++) {
            plot_icon_px(fb, pitch, x + dx, y + dy, col, alpha);
        }
    }
}

static void draw_default_strata_icon(uint32_t *fb, uint32_t pitch, int x, int y, int active) {
    uint32_t top_col = active ? 0x60A5FAU : 0x64748BU;
    uint32_t bot_col = active ? 0x2563EBU : 0x263244U;
    uint8_t top_a = active ? 235U : 175U;
    uint8_t bot_a = active ? 215U : 155U;

    fill_icon_rect(fb, pitch, x, y + 2, 10, 2, top_col, top_a);
    fill_icon_rect(fb, pitch, x + 2, y + 7, 8, 2, bot_col, bot_a);
}

static void draw_terminal_icon(uint32_t *fb, uint32_t pitch, int x, int y, int active) {
    uint8_t a = active ? 240U : 175U;
    uint32_t frame = active ? 0x162033U : 0x334155U;
    uint32_t prompt = active ? 0x4ADE80U : 0x64748BU;

    fill_icon_rect(fb, pitch, x, y + 1, 11, 9, frame, a);
    /* Tiny green '>' prompt */
    plot_icon_px(fb, pitch, x + 2, y + 4, prompt, a);
    plot_icon_px(fb, pitch, x + 3, y + 5, prompt, a);
    plot_icon_px(fb, pitch, x + 2, y + 6, prompt, a);
    /* Short cursor/bar */
    fill_icon_rect(fb, pitch, x + 5, y + 6, 3, 1, prompt, a);
}

static void draw_notepad_icon(uint32_t *fb, uint32_t pitch, int x, int y, int active) {
    uint8_t a = active ? 240U : 175U;
    uint32_t page = active ? 0xF8FAFCU : 0x94A3B8U;
    uint32_t spine = active ? 0x60A5FAU : 0x263244U;
    uint32_t line = active ? 0x64748BU : 0x334155U;

    fill_icon_rect(fb, pitch, x + 1, y + 1, 9, 9, page, a);
    fill_icon_rect(fb, pitch, x + 1, y + 1, 2, 9, spine, a);
    fill_icon_rect(fb, pitch, x + 5, y + 4, 3, 1, line, a);
    fill_icon_rect(fb, pitch, x + 5, y + 6, 3, 1, line, a);
}

static void draw_pulse_icon(uint32_t *fb, uint32_t pitch, int x, int y, int active) {
    uint8_t a = active ? 245U : 175U;
    uint32_t wave = active ? 0x60A5FAU : 0x64748BU;

    plot_icon_px(fb, pitch, x + 0, y + 6, wave, a);
    plot_icon_px(fb, pitch, x + 1, y + 6, wave, a);
    plot_icon_px(fb, pitch, x + 2, y + 5, wave, a);
    plot_icon_px(fb, pitch, x + 3, y + 3, wave, a);
    plot_icon_px(fb, pitch, x + 4, y + 1, wave, a);
    plot_icon_px(fb, pitch, x + 5, y + 4, wave, a);
    plot_icon_px(fb, pitch, x + 6, y + 8, wave, a);
    plot_icon_px(fb, pitch, x + 7, y + 5, wave, a);
    plot_icon_px(fb, pitch, x + 8, y + 6, wave, a);
    plot_icon_px(fb, pitch, x + 9, y + 6, wave, a);
    plot_icon_px(fb, pitch, x + 10, y + 6, wave, a);
}

static char lower_ascii(char c) {
    if (c >= 'A' && c <= 'Z') return (char)(c + ('a' - 'A'));
    return c;
}

static int title_contains_ci(const char *haystack, const char *needle) {
    if (!haystack || !needle || !*needle) return 0;
    for (int i = 0; haystack[i] != '\0'; i++) {
        int j = 0;
        while (needle[j] != '\0' && haystack[i + j] != '\0' &&
               lower_ascii(haystack[i + j]) == lower_ascii(needle[j])) {
            j++;
        }
        if (needle[j] == '\0') return 1;
    }
    return 0;
}

static void draw_window_title_emblem(uint32_t *fb, uint32_t pitch, const Window *win, int x, int y) {
    if (!fb || !win) return;
    int active = win->active;

    if (title_contains_ci(win->title, "terminal") || title_contains_ci(win->title, "shell")) {
        draw_terminal_icon(fb, pitch, x, y, active);
    } else if (title_contains_ci(win->title, "notepad") || title_contains_ci(win->title, ".txt")) {
        draw_notepad_icon(fb, pitch, x, y, active);
    } else if (title_contains_ci(win->title, "task") || title_contains_ci(win->title, "monitor")) {
        draw_pulse_icon(fb, pitch, x, y, active);
    } else {
        draw_default_strata_icon(fb, pitch, x, y, active);
    }
}

void window_blit(Window *win) {
    if (!win) return;
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;

    uint32_t pitch = vbe_get_pitch();
    int wx = win->x;
    int wy = win->y;
    int ww = win->width;
    int wh = win->height;
    int radius = strata_settings.corner_radius > 0 ? strata_settings.corner_radius : 8;
    int inner_r = radius > 1 ? radius - 1 : 0;
    uint32_t border_col = win->active ? 0x60A5FAU : 0x334155U;
    uint32_t title_col = win->active ? 0x0E1525U : 0x162033U;
    uint32_t title_line_col = win->active ? 0x1D4ED8U : 0x273549U;

      int sy0 = wy - 4 < 0 ? 0 : wy - 4;
      int sy1 = wy + wh + 4 >= 1080 ? 1079 : wy + wh + 4;
      int sx0_min = wx - 4 < 0 ? 0 : wx - 4;
      int sx1_max = wx + ww + 4 >= 1920 ? 1919 : wx + ww + 4;

      static const uint8_t shadow_alpha_lut[5] = {
          0U,
          (uint8_t)((16U * 110U) / 16U),
          (uint8_t)((9U * 110U) / 16U),
          (uint8_t)((4U * 110U) / 16U),
          (uint8_t)((1U * 110U) / 16U),
      };

      for (int py = sy0; py <= sy1; py++) {
          int y = py - wy;
          int dy = (y < 0) ? -y : ((y >= wh) ? (y - wh + 1) : 0);
          if (dy > 4) continue;

          int row_inside_y = (y >= 0 && y < wh);
          for (int px = sx0_min; px <= sx1_max; px++) {
              int x = px - wx;
              if (row_inside_y && x >= 0 && x < ww) {
                  if (wx + ww > px + 1) {
                      px = wx + ww - 1;
                  }
                  continue;
              }
              int dx = (x < 0) ? -x : ((x >= ww) ? (x - ww + 1) : 0);
              int dist = dx > dy ? dx : dy;
              if (dist <= 0 || dist > 4) continue;

              uint8_t inside = rounded_rect_coverage(x, y, ww, wh, radius);
              if (inside == 200) continue;

              uint8_t shadow_alpha = shadow_alpha_lut[dist];
              uint8_t inv_inside = (uint8_t)(200 - inside);
              uint8_t eff_alpha = (uint8_t)(((uint32_t)shadow_alpha * inv_inside) / 200);
              if (eff_alpha > 0) {
                  uint32_t *dest = fb + ((size_t)py * pitch + (size_t)px);
                  *dest = vbe_blend_pixel(0x020617U, *dest, eff_alpha);
              }
          }
      }

    int fast_x0 = radius > 2 ? radius : 2;
    int fast_x1 = ww - radius - 2;
    int fast_y0 = radius > WIN_TITLEBAR_HEIGHT ? radius : WIN_TITLEBAR_HEIGHT;
    int fast_y1 = wh - radius - 2;

    for (int y = -1; y <= wh; y++) {
        int py = wy + y;
        if (py < 0 || py >= 1080) continue;

        if (y >= fast_y0 && y <= fast_y1 && fast_x0 <= fast_x1) {
            int s0 = wx + fast_x0;
            int s1 = wx + fast_x1;
            if (s0 < 0) s0 = 0;
            if (s1 >= 1920) s1 = 1919;
            if (s0 <= s1) {
                uint32_t *row_dst = &fb[(size_t)py * pitch];
                int p = s0;
                if ((((uintptr_t)&row_dst[p]) & 7u) != 0 && p <= s1) {
                    row_dst[p++] = 0xFF1E293BU;
                }
                uint64_t *p64 = (uint64_t *)&row_dst[p];
                while (p + 1 <= s1) {
                    *p64++ = 0xFF1E293BFF1E293BULL;
                    p += 2;
                }
                while (p <= s1) {
                    row_dst[p++] = 0xFF1E293BU;
                }
            }

            for (int x = -1; x < fast_x0; x++) {
                int px = wx + x;
                if (px < 0 || px >= 1920) continue;
                uint8_t cov = rounded_rect_coverage(x, y, ww, wh, radius);
                if (cov == 0) continue;
                uint32_t color = (x == 0) ? border_col : 0x162033U;
                uint32_t *dst = &fb[(size_t)py * pitch + (size_t)px];
                *dst = (cov == 200) ? (0xFF000000U | color) : vbe_blend_pixel(color, *dst, cov);
            }

            for (int x = fast_x1 + 1; x <= ww; x++) {
                int px = wx + x;
                if (px < 0 || px >= 1920) continue;
                uint8_t cov = rounded_rect_coverage(x, y, ww, wh, radius);
                if (cov == 0) continue;
                uint32_t color = (x == ww - 1) ? border_col : 0x162033U;
                uint32_t *dst = &fb[(size_t)py * pitch + (size_t)px];
                *dst = (cov == 200) ? (0xFF000000U | color) : vbe_blend_pixel(color, *dst, cov);
            }
            continue;
        }

        for (int x = -1; x <= ww; x++) {
            int px = wx + x;
            if (px < 0 || px >= 1920) continue;

            uint8_t cov = rounded_rect_coverage(x, y, ww, wh, radius);
            if (cov == 0) continue;

            uint32_t color = 0x162033U;
            if (y < WIN_TITLEBAR_HEIGHT) {
                color = (y == WIN_TITLEBAR_HEIGHT - 1) ? title_line_col : title_col;
            } else if (x <= 0 || x >= ww - 1 || y >= wh - 1) {
                color = border_col;
            } else if (x < radius || x >= ww - radius || y < radius || y >= wh - radius) {
                uint8_t inner_cov = rounded_rect_coverage(x - 1, y - 1, ww - 2, wh - 2, inner_r);
                if (inner_cov < 200) color = border_col;
            }

            uint32_t *dst = &fb[(size_t)py * pitch + (size_t)px];
            uint32_t base_blended = (cov == 200) ? (0xFF000000U | color) : vbe_blend_pixel(color, *dst, cov);

            uint32_t btn_col = 0;
            uint8_t btn_alpha = 0;
            if (control_button_at(win, x, y, ww, &btn_col, &btn_alpha)) {
                uint8_t final_a = (uint8_t)(((uint32_t)btn_alpha * cov) / 200);
                *dst = vbe_blend_pixel(btn_col, base_blended, final_a);
            } else {
                *dst = base_blended;
            }
        }
    }

    /* Subtle top-edge highlight on active windows for clean depth */
    if (win->active && ww > 16 && wh > 12) {
        int rim_x0 = wx + 6;
        int rim_x1 = wx + ww - 6;
        int rim_y = wy + 1;
        if (rim_y >= 0 && rim_y < 1080) {
            if (rim_x0 < 0) rim_x0 = 0;
            if (rim_x1 > 1920) rim_x1 = 1920;
            for (int px = rim_x0; px < rim_x1; px++) {
                fb[(size_t)rim_y * pitch + (size_t)px] =
                    vbe_blend_pixel(0x7DD3FCU, fb[(size_t)rim_y * pitch + (size_t)px], 65U);
            }
        }
    }

    draw_button_glyphs(win, fb, pitch);

    if (ww > 84) {
        int emblem_y = wy + ((WIN_TITLEBAR_HEIGHT - 11) / 2);
        if (emblem_y < 0) emblem_y = 0;
        draw_window_title_emblem(fb, pitch, win, wx + 11, emblem_y);
    }

    if (win->title[0] != '\0' && ww > 98) {
        int clip_x1 = wx + 25;
        int clip_y1 = wy + 2;
        int clip_x2 = wx + ww - 68;
        int clip_y2 = wy + WIN_TITLEBAR_HEIGHT - 2;
        if (clip_x1 < 0) clip_x1 = 0;
        if (clip_y1 < 0) clip_y1 = 0;
        if (clip_x2 > 1920) clip_x2 = 1920;
        if (clip_y2 > 1080) clip_y2 = 1080;

        if (clip_x2 > clip_x1 && clip_y2 > clip_y1) {
            uint32_t title_fg = win->active ? 0xF8FAFCU : 0x94A3B8U;
            vbe_draw_smooth_string(wx + 27, wy + 9, win->title, 1, title_fg, fb, pitch,
                                   clip_x1, clip_y1, clip_x2, clip_y2);
        }
    }
}
