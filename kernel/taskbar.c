#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/sound.h"

extern void start_menu_toggle(void);
extern Window terminal_win;
extern Window taskmgr_win;
extern Window filemanager_win;
extern Window settings_win;
extern Window browser_win;
extern void bring_to_front(int win_idx);
extern Window *window_list[];
extern int total_windows;

extern unsigned char _binary_terminal_raw_start[];
extern unsigned char _binary_computer_raw_start[];
extern unsigned char _binary_taskmgr_raw_start[];
extern unsigned char _binary_settings_raw_start[];
extern unsigned char _binary_browser_raw_start[];

static inline unsigned char cmos_read(unsigned char reg) {
    __asm__ __volatile__("outb %0, $0x70" : : "a"(reg));
    unsigned char res;
    __asm__ __volatile__("inb $0x71, %0" : "=a"(res));
    return res;
}

static unsigned char bcd_to_bin(unsigned char bcd) {
    return (bcd & 0x0F) + ((bcd >> 4) * 10);
}

static void draw_icon_raw(unsigned char *raw, int dest_x, int dest_y, uint32_t *fb, uint32_t pitch) {
    if (!raw) return;
    for (int ry = 0; ry < 24; ry++) {
        for (int rx = 0; rx < 24; rx++) {
            int src_rx = (rx * 32) / 24;
            int src_ry = (ry * 32) / 24;
            uint32_t pixel = *((uint32_t*)(raw + (src_ry * 32 + src_rx) * 4));
            uint32_t a = (pixel >> 24) & 0xFF;
            if (a > 10) {
                int px = dest_x + rx;
                int py = dest_y + ry;
                if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                    fb[py * pitch + px] = vbe_blend_pixel(pixel & 0x00FFFFFFU, fb[py * pitch + px], (uint8_t)a);
                }
            }
        }
    }
}

static int isqrt_pill(int v) {
    if (v <= 0) return 0;
    int res = 0;
    int bit = 1 << 14;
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
    return res;
}

static void draw_soft_pill(int x0, int y0, int w, int h, uint32_t color, uint8_t alpha, uint32_t *fb, uint32_t pitch) {
    if (!fb || w <= 0 || h <= 0 || alpha == 0) return;

    /* True capsule/stadium geometry: radius driven by height/2 so top & bottom stay flat */
    int r = h / 2;
    int max_r = w / 2;
    if (r > max_r) r = max_r;
    if (r < 0) r = 0;

    int y_start = y0 < 0 ? 0 : y0;
    int y_end = y0 + h > 1080 ? 1080 : y0 + h;
    int x_start = x0 < 0 ? 0 : x0;
    int x_end = x0 + w > 1920 ? 1920 : x0 + w;
    if (x_start >= x_end || y_start >= y_end) return;

    int cap_l = x0 + r;
    int cap_r = x0 + w - 1 - r;
    int cy = y0 + (h / 2);
    uint32_t rgb = color & 0x00FFFFFFU;
    uint32_t solid_rgb = 0xFF000000U | rgb;

    uint8_t a_outer = (alpha == 255) ? 65 : (uint8_t)(((uint32_t)alpha * 65U) / 255U);
    uint8_t a_inner = (alpha == 255) ? 195 : (uint8_t)(((uint32_t)alpha * 195U) / 255U);
    int max_d = r + 1;
    int max_d2 = max_d * max_d;
    int inner_r = (r > 1) ? (r - 1) : 0;
    int inner_r2 = inner_r * inner_r;

    for (int y = y_start; y < y_end; y++) {
        uint32_t *row = fb + (size_t)y * pitch;
        int dy = y - cy;
        int dy2 = dy * dy;

        for (int x = x_start; x < x_end; x++) {
            uint8_t a = alpha;
            if (r > 0 && x < cap_l) {
                int dx = x - cap_l;
                int d2 = dx * dx + dy2;
                if (d2 > max_d2) continue;
                if (d2 >= inner_r2) {
                    int dist = isqrt_pill(d2);
                    if (dist > r) {
                        a = a_outer;
                    } else if (dist == r) {
                        a = a_inner;
                    }
                }
            } else if (r > 0 && x > cap_r) {
                int dx = x - cap_r;
                int d2 = dx * dx + dy2;
                if (d2 > max_d2) continue;
                if (d2 >= inner_r2) {
                    int dist = isqrt_pill(d2);
                    if (dist > r) {
                        a = a_outer;
                    } else if (dist == r) {
                        a = a_inner;
                    }
                }
            }

            if (a == 255) {
                row[x] = solid_rgb;
            } else if (a > 0) {
                row[x] = vbe_blend_pixel(rgb, row[x], a);
            }
        }
    }
}

void taskbar_draw(void) {
    uint32_t *fb = vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

      /* Floating frosted top bar inspired by reference UI */
      int bar_x = 18;
      int bar_y = 6;
      int bar_w = 1920 - 36;
      int bar_h = 34;
      int bar_mid_y = bar_y + (bar_h / 2);

      draw_soft_pill(bar_x + 2, bar_y + 3, bar_w, bar_h, 0x020617, 140, fb, pitch);
      draw_soft_pill(bar_x, bar_y, bar_w, bar_h, 0x0A0F1A, 168, fb, pitch);
      draw_soft_pill(bar_x, bar_y, bar_w, 1, 0x94A3B8, 85, fb, pitch);
      draw_soft_pill(bar_x, bar_y + bar_h - 1, bar_w, 1, 0x334155, 110, fb, pitch);
      draw_soft_pill(bar_x, bar_y, 1, bar_h, 0x334155, 90, fb, pitch);
      draw_soft_pill(bar_x + bar_w - 1, bar_y, 1, bar_h, 0x334155, 90, fb, pitch);

      /* Left APPS pill + compact window/status dots */
      int apps_x = bar_x + 10;
      int apps_w = 68;
      int apps_h = 22;
      int apps_y = bar_y + ((bar_h - apps_h) / 2);
      draw_soft_pill(apps_x, apps_y, apps_w, apps_h, 0x162033, 190, fb, pitch);
      draw_soft_pill(apps_x, apps_y, apps_w, 1, 0x263244, 110, fb, pitch);
      draw_soft_pill(apps_x, apps_y + apps_h - 1, apps_w, 1, 0x263244, 110, fb, pitch);
      draw_soft_pill(apps_x, apps_y, 1, apps_h, 0x263244, 110, fb, pitch);
      draw_soft_pill(apps_x + apps_w - 1, apps_y, 1, apps_h, 0x263244, 110, fb, pitch);
      int apps_tw = vbe_measure_smooth_string("APPS", 1);
      int apps_tx = apps_x + ((apps_w - apps_tw) / 2);
      if (apps_tx < apps_x + 4) apps_tx = apps_x + 4;
      vbe_draw_smooth_string(apps_tx, apps_y + 4, "APPS", 1, 0x93C5FD, fb, pitch, apps_x + 2, apps_y, apps_x + apps_w - 2, apps_y + apps_h);

      /* Compact active-window dot strip beside APPS */
      int dots_x = apps_x + apps_w + 12;
      draw_soft_pill(dots_x, bar_mid_y - 3, 6, 6, 0x94A3B8, 170, fb, pitch);
      draw_soft_pill(dots_x + 12, bar_mid_y - 3, 6, 6, 0x94A3B8, 170, fb, pitch);
      draw_soft_pill(dots_x + 24, bar_mid_y - 3, 18, 6, 0x263244, 230, fb, pitch);

      unsigned char rtc_h = bcd_to_bin(cmos_read(0x04));
      unsigned char rtc_m = bcd_to_bin(cmos_read(0x02));
      unsigned char rtc_s = bcd_to_bin(cmos_read(0x00));

      char time_str[9];
      time_str[0] = '0' + (rtc_h / 10);
      time_str[1] = '0' + (rtc_h % 10);
      time_str[2] = ':';
      time_str[3] = '0' + (rtc_m / 10);
      time_str[4] = '0' + (rtc_m % 10);
      time_str[5] = ':';
      time_str[6] = '0' + (rtc_s / 10);
      time_str[7] = '0' + (rtc_s % 10);
      time_str[8] = '\0';

      /* Centered time readout inside top bar */
      int c_w = 104;
      int c_h = 22;
      int c_x = (1920 - c_w) / 2;
      int c_y = bar_y + ((bar_h - c_h) / 2);
      int t_w = vbe_measure_smooth_string(time_str, 1);
      int t_x = c_x + ((c_w - t_w) / 2);
      vbe_draw_smooth_string(t_x, c_y + 4, time_str, 1, 0xF8FAFC, fb, pitch, bar_x + 140, bar_y, bar_x + bar_w - 160, bar_y + bar_h);

      /* Right-side status cluster (Wi-Fi, speaker, battery) */
      int status_w = 124;
      int status_h = 22;
      int status_x = (bar_x + bar_w) - 10 - status_w;
      int status_y = bar_y + ((bar_h - status_h) / 2);
      draw_soft_pill(status_x, status_y, status_w, status_h, 0x162033, 175, fb, pitch);

      int wx = status_x + 10;
      int wy = bar_mid_y - 7;
      int wcx = wx + 9;
      int wcy = wy + 15;
      for (int dy = -13; dy <= -2; dy++) {
          for (int dx = -12; dx <= 12; dx++) {
              int adx = dx < 0 ? -dx : dx;
              if (adx > (-dy) + 1) continue;
              int d2 = dx * dx + dy * dy;
              uint32_t col = 0xE2E8F0;
              uint8_t alpha = 0;
              if (d2 >= 148 && d2 <= 172) alpha = 225;
              else if (d2 >= 84 && d2 <= 104) alpha = 230;
              else if (d2 >= 30 && d2 <= 46) { col = 0x7DD3FC; alpha = 240; }
              if (alpha > 0) {
                  int px = wcx + dx;
                  int py = wcy + dy;
                  if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                      fb[py * pitch + px] = vbe_blend_pixel(col, fb[py * pitch + px], alpha);
                  }
              }
          }
      }
      draw_soft_pill(wcx - 1, wcy - 2, 3, 3, 0xF8FAFC, 255, fb, pitch);

      int vx = status_x + 46;
      int vy = bar_mid_y - 6;
      draw_soft_pill(vx + 1, vy + 6, 3, 5, 0xF8FAFC, 245, fb, pitch);
      for (int row = 0; row <= 10; row++) {
          int half_open = (row < 5) ? (4 - row) : (row - 5);
          int py = vy + 3 + row;
          int x_start = vx + 4;
          int x_end = vx + 8 - (half_open / 2);
          if (x_end >= x_start) {
              draw_soft_pill(x_start, py, x_end - x_start + 1, 1, 0xF8FAFC, 245, fb, pitch);
          }
      }
      int scx = vx + 8;
      int scy = vy + 8;
      if (!sound_is_muted()) {
          for (int dy = -6; dy <= 6; dy++) {
              for (int dx = 1; dx <= 7; dx++) {
                  int d2 = dx * dx + dy * dy;
                  uint32_t col = 0xCBD5E1;
                  uint8_t alpha = 0;
                  if (d2 >= 11 && d2 <= 18 && dx <= 4) alpha = 220;
                  else if (d2 >= 28 && d2 <= 39 && dx <= 6) { col = 0x7DD3FC; alpha = 215; }
                  if (alpha > 0) {
                      int px = scx + dx;
                      int py = scy + dy;
                      if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                          fb[py * pitch + px] = vbe_blend_pixel(col, fb[py * pitch + px], alpha);
                      }
                  }
              }
          }
      } else {
          for (int k = -3; k <= 3; k++) {
              int x1 = scx + 4 + k;
              int y1 = scy + k;
              int y2 = scy - k;
              if (x1 >= 0 && x1 < 1920 && y1 >= 0 && y1 < 1080) fb[y1 * pitch + x1] = vbe_blend_pixel(0xF87171, fb[y1 * pitch + x1], 245);
              if (x1 >= 0 && x1 < 1920 && y2 >= 0 && y2 < 1080) fb[y2 * pitch + x1] = vbe_blend_pixel(0xF87171, fb[y2 * pitch + x1], 245);
          }
      }

      int bat_x = status_x + 86;
      int bat_y = bar_mid_y - 6;
      int bat_w = 24;
      int bat_h = 12;
      int charge_pct = 85;
      draw_soft_pill(bat_x + 1, bat_y, bat_w - 2, 1, 0xCBD5E1, 210, fb, pitch);
      draw_soft_pill(bat_x + 1, bat_y + bat_h - 1, bat_w - 2, 1, 0xCBD5E1, 210, fb, pitch);
      draw_soft_pill(bat_x, bat_y + 1, 1, bat_h - 2, 0xCBD5E1, 210, fb, pitch);
      draw_soft_pill(bat_x + bat_w - 1, bat_y + 1, 1, bat_h - 2, 0xCBD5E1, 210, fb, pitch);
      draw_soft_pill(bat_x + bat_w, bat_y + 4, 2, bat_h - 8, 0xCBD5E1, 195, fb, pitch);
      int fill_w = ((bat_w - 6) * charge_pct) / 100;
      if (fill_w < 2) fill_w = 2;
      draw_soft_pill(bat_x + 3, bat_y + 3, fill_w, bat_h - 6, 0x34D399, 240, fb, pitch);

      Window *apps[] = { &terminal_win, &filemanager_win, &taskmgr_win, &settings_win, &browser_win };
      unsigned char *icons[] = {
          _binary_terminal_raw_start,
          _binary_computer_raw_start,
          _binary_taskmgr_raw_start,
          _binary_settings_raw_start,
          _binary_browser_raw_start
      };

      /* Translucent frosted-glass floating dock pill behind app icons */
      int dock_w = 328;
      int dock_h = 42;
      int dock_x = (1920 - dock_w) / 2;
      int dock_y = 1033;

      draw_soft_pill(dock_x + 2, dock_y + 3, dock_w, dock_h, 0x020617, 125, fb, pitch);
      draw_soft_pill(dock_x, dock_y, dock_w, dock_h, 0x0A0F1A, 145, fb, pitch);
      draw_soft_pill(dock_x + 14, dock_y, (dock_w - 28) / 2, 1, 0x334155, 145, fb, pitch);
      draw_soft_pill(dock_x + 14 + (dock_w - 28) / 2, dock_y, (dock_w - 28) / 2, 1, 0xA855F7, 130, fb, pitch);

      int bx = dock_x + 12;
      for (int i = 0; i < 5; i++) {
          int is_focused = apps[i]->visible && apps[i]->active;
          int is_running = apps[i]->visible && !apps[i]->active;
          int iy = is_focused ? (dock_y + 3) : (dock_y + 5);
          unsigned int tile_col = is_focused ? 0x2563EB : (is_running ? 0x1A2538 : 0x162032);
          uint8_t tile_alpha = is_focused ? 82 : (is_running ? 145 : 120);

          draw_soft_pill(bx, iy, 48, 32, tile_col, tile_alpha, fb, pitch);
          draw_soft_pill(bx + 7, iy, 34, 1, is_focused ? 0x7DD3FC : 0x94A3B8, is_focused ? 165 : 48, fb, pitch);
          draw_icon_raw(icons[i], bx + 12, iy + 4, fb, pitch);

          if (is_focused) {
              draw_soft_pill(bx + 11, dock_y + dock_h - 4, 26, 3, 0x334155, 250, fb, pitch);
          } else if (is_running) {
              draw_soft_pill(bx + 19, dock_y + dock_h - 3, 10, 2, 0x94A3B8, 185, fb, pitch);
          }
          bx += 62;
      }
  }

  void taskbar_handle_click(int mx, int my) {
      if (my >= 6 && my < 44) {
          if (mx >= 26 && mx <= 108) {
              sound_play_click();
              start_menu_toggle();
              return;
          }
          if (mx >= 1800 && mx <= 1836) {
              int now_muted = sound_toggle_mute();
              taskbar_draw();
              if (!now_muted) {
                  sound_play_notify();
              }
              return;
          }
      }

      int dock_w = 328;
      int dock_h = 42;
      int dock_x = (1920 - dock_w) / 2;
      int dock_y = 1033;
      if (my >= dock_y && my < dock_y + dock_h) {
          Window *apps[] = { &terminal_win, &filemanager_win, &taskmgr_win, &settings_win, &browser_win };
          int bx = dock_x + 12;
          for (int i = 0; i < 5; i++) {
              if (mx >= bx && mx < bx + 48) {
                  apps[i]->visible = 1;
                  apps[i]->minimized = 0;
                  for (int w = 0; w < total_windows; w++) {
                      if (window_list[w] == apps[i]) {
                          bring_to_front(w);
                          break;
                      }
                  }
                  break;
              }
              bx += 62;
          }
      }
  }
