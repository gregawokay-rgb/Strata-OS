#include <stdint.h>
#include "../include/terminal.h"
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/strata_settings.h"

extern Window terminal_win;

#define TERM_COLS 100
#define TERM_HIST_ROWS 128

static char text_buffer[TERM_HIST_ROWS][TERM_COLS + 1];
static int cursor_x = 0;
static int cursor_y = 0;
static int scroll_offset = 0;
static int dragging_scrollbar = 0;
static uint32_t term_blink_frame = 0;

static int term_visible_rows(void) {
    int row_step = strata_settings.compact_terminal ? 14 : 18;
    int inner_h = terminal_win.height - 36;
    if (inner_h < row_step) return 1;
    return inner_h / row_step;
}

static int term_max_scroll(void) {
    int total_lines = cursor_y + 1;
    int vis = term_visible_rows();
    if (total_lines <= vis) return 0;
    return total_lines - vis;
}

static void term_scrollbar_rect(int *out_x, int *out_y1, int *out_y2) {
    int track_w = 12;
    int track_x = terminal_win.x + terminal_win.width - track_w - 4;
    int track_y1 = terminal_win.y + 32;
    int track_y2 = terminal_win.y + terminal_win.height - 4;
    if (out_x) *out_x = track_x;
    if (out_y1) *out_y1 = track_y1;
    if (out_y2) *out_y2 = track_y2;
}

static void term_draw_caret(int x, int y, int h, uint32_t *fb, uint32_t pitch,
                           int clip_l, int clip_t, int clip_r, int clip_b) {
    if (!fb || h < 4) return;
    for (int py = y - 1; py <= y + h; py++) {
        if (py < clip_t || py >= clip_b || py < 0 || py >= 1080) continue;
        for (int px = x - 1; px <= x + 2; px++) {
            if (px < clip_l || px >= clip_r || px < 0 || px >= 1920) continue;
            fb[py * pitch + px] = 0x050A12;
        }
    }
    for (int py = y; py < y + h; py++) {
        if (py < clip_t || py >= clip_b || py < 0 || py >= 1080) continue;
        for (int px = x; px < x + 2; px++) {
            if (px < clip_l || px >= clip_r || px < 0 || px >= 1920) continue;
            fb[py * pitch + px] = 0x93C5FD;
        }
    }
}

void terminal_init(void) {
    cursor_x = 0;
    cursor_y = 0;
    scroll_offset = 0;
    dragging_scrollbar = 0;
    term_blink_frame = 0;
    for (int i = 0; i < TERM_HIST_ROWS; i++) {
        for (int j = 0; j <= TERM_COLS; j++) {
            text_buffer[i][j] = '\0';
        }
    }
}

void print_char(char c) {
    if (c == '\r') return;
    term_blink_frame = 0;

    if (c == '\n') {
        cursor_x = 0;
        cursor_y++;
        if (cursor_y >= TERM_HIST_ROWS) {
            for (int i = 0; i < TERM_HIST_ROWS - 1; i++) {
                for (int j = 0; j <= TERM_COLS; j++) {
                    text_buffer[i][j] = text_buffer[i + 1][j];
                }
            }
            for (int j = 0; j <= TERM_COLS; j++) {
                text_buffer[TERM_HIST_ROWS - 1][j] = '\0';
            }
            cursor_y = TERM_HIST_ROWS - 1;
        }
        if (scroll_offset > 0 && !dragging_scrollbar) {
            scroll_offset++;
            int max_s = term_max_scroll();
            if (scroll_offset > max_s) scroll_offset = max_s;
        }
    } else if (c == '\b') {
        if (cursor_x > 0) {
            cursor_x--;
            text_buffer[cursor_y][cursor_x] = '\0';
        }
    } else {
        if (cursor_x >= TERM_COLS - 1) {
            print_char('\n');
        }
        text_buffer[cursor_y][cursor_x] = c;
        cursor_x++;
        text_buffer[cursor_y][cursor_x] = '\0';
    }
}

void terminal_print(const char *str) {
    if (!str) return;
    for (int i = 0; str[i] != '\0'; i++) {
        print_char(str[i]);
    }
}

void terminal_scroll_up(void) {
    int max_s = term_max_scroll();
    scroll_offset += 3;
    if (scroll_offset > max_s) scroll_offset = max_s;
}

void terminal_scroll_down(void) {
    scroll_offset -= 3;
    if (scroll_offset < 0) scroll_offset = 0;
}

void terminal_set_scroll_pos(int pos_y, int sb_y1, int sb_y2) {
    int max_s = term_max_scroll();
    if (max_s <= 0 || sb_y2 <= sb_y1) {
        scroll_offset = 0;
        return;
    }
    int rel = pos_y - sb_y1;
    int span = sb_y2 - sb_y1;
    if (rel < 0) rel = 0;
    if (rel > span) rel = span;

    int from_top = (rel * max_s) / span;
    scroll_offset = max_s - from_top;
    if (scroll_offset < 0) scroll_offset = 0;
    if (scroll_offset > max_s) scroll_offset = max_s;
}

int terminal_handle_scrollbar_click(int mx, int my) {
    if (!terminal_win.visible || terminal_win.minimized) return 0;

    int track_x, track_y1, track_y2;
    term_scrollbar_rect(&track_x, &track_y1, &track_y2);

    if (mx >= terminal_win.x + terminal_win.width - 24 &&
        mx <= terminal_win.x + terminal_win.width + 2 &&
        my >= track_y1 && my <= track_y2) {
        dragging_scrollbar = 1;
        terminal_set_scroll_pos(my, track_y1, track_y2);
        terminal_redraw();
        return 1;
    }
    return 0;
}

int terminal_handle_scrollbar_drag(int mx, int my, int mouse_down) {
    (void)mx;
    if (!mouse_down) {
        dragging_scrollbar = 0;
        return 0;
    }
    if (!dragging_scrollbar) return 0;
    if (!terminal_win.visible || terminal_win.minimized) {
        dragging_scrollbar = 0;
        return 0;
    }

    int track_x, track_y1, track_y2;
    term_scrollbar_rect(&track_x, &track_y1, &track_y2);
    terminal_set_scroll_pos(my, track_y1, track_y2);
    terminal_redraw();
    return 1;
}

void terminal_redraw(void) {
    uint32_t *fb = vbe_get_framebuffer();
    if (!fb || !terminal_win.visible || terminal_win.minimized) return;

    term_blink_frame++;
    int cursor_on = ((term_blink_frame / 18) % 2) == 0;

    uint32_t pitch = vbe_get_pitch();
    int wx = terminal_win.x;
    int wy = terminal_win.y;
    int ww = terminal_win.width;
    int wh = terminal_win.height;

    int content_l = wx + 3;
    int content_t = wy + 31;
    int content_r = wx + ww - 20;
    int content_b = wy + wh - 3;

    int fill_r = wx + ww - 3;
    if (fill_r > 1920) fill_r = 1920;

    int fill_l = content_l < 0 ? 0 : content_l;
    int fill_t = content_t < 0 ? 0 : content_t;
    int fill_b = content_b > 1080 ? 1080 : content_b;
    const uint32_t term_alpha = 205U;
    const uint32_t term_inv = 255U - term_alpha;
    const uint32_t term_r_fg = 0x06U * term_alpha;
    const uint32_t term_g_fg = 0x0BU * term_alpha;
    const uint32_t term_b_fg = 0x16U * term_alpha;
    for (int py = fill_t; py < fill_b; py++) {
        uint32_t *row = fb + (size_t)py * pitch;
        for (int px = fill_l; px < fill_r; px++) {
            uint32_t bg = row[px];
            uint32_t pr = term_r_fg + ((bg >> 16) & 0xFFU) * term_inv;
            uint32_t pg = term_g_fg + ((bg >> 8) & 0xFFU) * term_inv;
            uint32_t pb = term_b_fg + (bg & 0xFFU) * term_inv;
            uint32_t r = (pr + 1U + (pr >> 8)) >> 8;
            uint32_t g = (pg + 1U + (pg >> 8)) >> 8;
            uint32_t b = (pb + 1U + (pb >> 8)) >> 8;
            row[px] = 0xFF000000U | (r << 16) | (g << 8) | b;
        }
    }
    if (fill_t < fill_b) {
        uint32_t *top_row = fb + (size_t)fill_t * pitch;
        for (int px = fill_l; px < fill_r; px++) {
            top_row[px] = vbe_blend_pixel(0x38BDF8U, top_row[px], 130U);
        }
    }






    int vis = term_visible_rows();
    int row_step = strata_settings.compact_terminal ? 14 : 18;
    int max_s = term_max_scroll();
    if (scroll_offset > max_s) scroll_offset = max_s;

    int bottom_line = cursor_y - scroll_offset;
    if (bottom_line < 0) bottom_line = 0;
    int top_line = bottom_line - vis + 1;
    if (top_line < 0) top_line = 0;

    int row = 0;
    for (int idx = top_line; idx <= bottom_line && row < vis; idx++) {
        int line_y = wy + 34 + row * row_step;
        int cx = wx + 10;
        for (int col = 0; col < TERM_COLS; col++) {
            char c = text_buffer[idx][col];
            if (c == '\0') break;
            if (cx >= content_r) {
                row++;
                if (row >= vis) break;
                line_y = wy + 34 + row * row_step;
                cx = wx + 10;
            }
            cx += vbe_draw_term_text(
                cx, line_y, c, 0x22C55E,
                fb, pitch, content_l, content_t, content_r, content_b
            );
        }
        if (idx == cursor_y && scroll_offset == 0 && row < vis) {
            if (cursor_on) {
                int caret_h = row_step - 1;
                if (caret_h < 10) caret_h = 10;
                int caret_y = line_y + ((row_step - caret_h) / 2) + 2;
                term_draw_caret(cx, caret_y, caret_h, fb, pitch,
                                content_l, content_t, content_r, content_b);
            }
        }
        row++;
    }

    int track_x, track_y, track_y2;
    term_scrollbar_rect(&track_x, &track_y, &track_y2);
    int track_w = 12;
    int track_h = track_y2 - track_y;

    if (track_h >= 24 && track_x > wx + 6) {
        for (int py = track_y; py < track_y + track_h; py++) {
            if (py < 0 || py >= 1080) continue;
            for (int px = track_x; px < track_x + track_w; px++) {
                if (px < 0 || px >= 1920) continue;
                uint32_t col = (px == track_x || px == track_x + track_w - 1) ? 0x1E293B : 0x0B1220;
                fb[py * pitch + px] = vbe_blend_pixel(col, fb[py * pitch + px], 215);
            }
        }

        int total_lines = cursor_y + 1;
        int thumb_h = (vis * track_h) / (total_lines > 0 ? total_lines : 1);
        if (thumb_h < 24) thumb_h = 24;
        if (thumb_h > track_h - 4) thumb_h = track_h - 4;

        int travel = track_h - thumb_h - 4;
        int thumb_y = track_y + 2;
        if (max_s > 0 && travel > 0) {
            int from_top = max_s - scroll_offset;
            thumb_y = track_y + 2 + ((from_top * travel) / max_s);
        }


        int thumb_x = track_x + 2;
        int thumb_w = track_w - 4;
        uint32_t thumb_col = dragging_scrollbar ? 0x38BDF8 : 0x64748B;

        for (int py = thumb_y; py < thumb_y + thumb_h; py++) {
            if (py < 0 || py >= 1080) continue;
            for (int px = thumb_x; px < thumb_x + thumb_w; px++) {
                if (px < 0 || px >= 1920) continue;
                uint8_t a = 240;
                if ((px == thumb_x || px == thumb_x + thumb_w - 1) &&
                    (py == thumb_y || py == thumb_y + thumb_h - 1)) {
                    a = 95;
                }
                fb[py * pitch + px] = vbe_blend_pixel(thumb_col, fb[py * pitch + px], a);
            }
        }
    }
}

void terminal_draw(void) {
    terminal_redraw();
}
