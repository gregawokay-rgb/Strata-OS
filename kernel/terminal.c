#include <stdint.h>
#include "../include/terminal.h"
#include "../include/window.h"
#include "../include/vbe.h"

extern Window terminal_win;

#define TERM_COLS 80
#define TERM_ROWS 32

static char text_buffer[TERM_ROWS][TERM_COLS + 1];
static int cursor_x = 0;
static int cursor_y = 0;
static int scroll_offset = 0;

static const unsigned char font_8x8[128][8] = {
    ['A'] = {0x18, 0x24, 0x42, 0x42, 0x7E, 0x42, 0x42, 0x00},
    ['B'] = {0x7C, 0x42, 0x42, 0x7C, 0x42, 0x42, 0x7C, 0x00},
    ['C'] = {0x3C, 0x42, 0x40, 0x40, 0x40, 0x42, 0x3C, 0x00},
    ['D'] = {0x78, 0x44, 0x42, 0x42, 0x42, 0x44, 0x78, 0x00},
    ['E'] = {0x7E, 0x40, 0x40, 0x7C, 0x40, 0x40, 0x7E, 0x00},
    ['F'] = {0x7E, 0x40, 0x40, 0x7C, 0x40, 0x40, 0x40, 0x00},
    ['G'] = {0x3C, 0x42, 0x40, 0x4E, 0x42, 0x42, 0x3C, 0x00},
    ['H'] = {0x42, 0x42, 0x42, 0x7E, 0x42, 0x42, 0x42, 0x00},
    ['I'] = {0x3E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x3E, 0x00},
    ['J'] = {0x1E, 0x04, 0x04, 0x04, 0x44, 0x44, 0x38, 0x00},
    ['K'] = {0x42, 0x44, 0x48, 0x30, 0x48, 0x44, 0x42, 0x00},
    ['L'] = {0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x7E, 0x00},
    ['M'] = {0x41, 0x63, 0x55, 0x49, 0x41, 0x41, 0x41, 0x00},
    ['N'] = {0x42, 0x62, 0x52, 0x4A, 0x46, 0x42, 0x42, 0x00},
    ['O'] = {0x3C, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3C, 0x00},
    ['P'] = {0x7C, 0x42, 0x42, 0x7C, 0x40, 0x40, 0x40, 0x00},
    ['Q'] = {0x3C, 0x42, 0x42, 0x42, 0x52, 0x4A, 0x3C, 0x00},
    ['R'] = {0x7C, 0x42, 0x42, 0x7C, 0x48, 0x44, 0x42, 0x00},
    ['S'] = {0x3C, 0x42, 0x40, 0x3C, 0x02, 0x42, 0x3C, 0x00},
    ['T'] = {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},
    ['U'] = {0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3C, 0x00},
    ['V'] = {0x42, 0x42, 0x42, 0x42, 0x24, 0x24, 0x18, 0x00},
    ['W'] = {0x41, 0x41, 0x41, 0x49, 0x55, 0x63, 0x41, 0x00},
    ['X'] = {0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x42, 0x00},
    ['Y'] = {0x42, 0x42, 0x24, 0x18, 0x18, 0x18, 0x18, 0x00},
    ['Z'] = {0x7E, 0x04, 0x08, 0x10, 0x20, 0x40, 0x7E, 0x00},
    ['0'] = {0x3C, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00},
    ['1'] = {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00},
    ['2'] = {0x3C, 0x66, 0x06, 0x1C, 0x30, 0x60, 0x7E, 0x00},
    ['3'] = {0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00},
    ['4'] = {0x0C, 0x1C, 0x2C, 0x4C, 0x7F, 0x0C, 0x0C, 0x00},
    ['5'] = {0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00},
    ['6'] = {0x3C, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00},
    ['7'] = {0x7E, 0x06, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x00},
    ['8'] = {0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00},
    ['9'] = {0x3C, 0x66, 0x66, 0x3E, 0x06, 0x60, 0x3C, 0x00},
    ['\\'] = {0x40, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x00},
    ['/'] = {0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x00},
    [':'] = {0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00},
    [';'] = {0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x10, 0x20},
    ['='] = {0x00, 0x00, 0x7E, 0x00, 0x7E, 0x00, 0x00, 0x00},
    ['-'] = {0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00},
    ['_'] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7E, 0x00},
    ['?'] = {0x3C, 0x42, 0x02, 0x0C, 0x10, 0x00, 0x10, 0x00},
    ['['] = {0x3C, 0x20, 0x20, 0x20, 0x20, 0x20, 0x3C, 0x00},
    [']'] = {0x3C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x3C, 0x00},
    ['<'] = {0x06, 0x0C, 0x18, 0x30, 0x18, 0x0C, 0x06, 0x00},
    ['>'] = {0x48, 0x24, 0x12, 0x09, 0x12, 0x24, 0x48, 0x00},
    ['"'] = {0x24, 0x24, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00},
    ['\''] = {0x18, 0x18, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00},
    [' '] = {0},
};

void terminal_init(void) {
    cursor_x = 0;
    cursor_y = 0;
    scroll_offset = 0;
    for (int i = 0; i < TERM_ROWS; i++) {
        for (int j = 0; j <= TERM_COLS; j++) {
            text_buffer[i][j] = '\0';
        }
    }
}

static void draw_char(int x, int y, char c, uint32_t *fb, uint32_t pitch) {
    if (c >= 'a' && c <= 'z') c -= 32;
    for (int row = 0; row < 8; row++) {
        unsigned char line = font_8x8[(unsigned char)c][row];
        for (int col = 0; col < 8; col++) {
            if (line & (1 << (7 - col))) {
                int px = terminal_win.x + 8 + x * 8 + col;
                int py = terminal_win.y + 32 + y * 12 + row;
                if (px >= terminal_win.x + 4 && px < terminal_win.x + terminal_win.width - 20 &&
                    py >= terminal_win.y + 28 && py < terminal_win.y + terminal_win.height - 4) {
                    fb[py * pitch + px] = 0x00FF00;
                }
            }
        }
    }
}

void print_char(char c) {
    if (c == '\n') {
        cursor_x = 0;
        cursor_y++;
        if (cursor_y >= TERM_ROWS) {
            for (int i = 0; i < TERM_ROWS - 1; i++) {
                for (int j = 0; j <= TERM_COLS; j++) {
                    text_buffer[i][j] = text_buffer[i + 1][j];
                }
            }
            for (int j = 0; j <= TERM_COLS; j++) {
                text_buffer[TERM_ROWS - 1][j] = '\0';
            }
            cursor_y = TERM_ROWS - 1;
        }
    } else if (c == '\b') {
        if (cursor_x > 0) {
            cursor_x--;
            text_buffer[cursor_y][cursor_x] = '\0';
        }
    } else {
        if (cursor_x < TERM_COLS - 1) {
            text_buffer[cursor_y][cursor_x] = c;
            cursor_x++;
            text_buffer[cursor_y][cursor_x] = '\0';
        }
    }
    scroll_offset = 0;
}

void terminal_print(const char *str) {
    for (int i = 0; str[i] != '\0'; i++) {
        print_char(str[i]);
    }
}

void terminal_scroll_up(void) {
    if (scroll_offset < TERM_ROWS - 5) scroll_offset++;
}

void terminal_scroll_down(void) {
    if (scroll_offset > 0) scroll_offset--;
}

void terminal_set_scroll_pos(int pos_y, int sb_y1, int sb_y2) {
    (void)pos_y;
    (void)sb_y1;
    (void)sb_y2;
    scroll_offset = 0;
}

void terminal_redraw(void) {
    uint32_t *fb = vbe_get_framebuffer();
    if (!fb || !terminal_win.visible) return;

    uint32_t pitch = vbe_get_pitch();

    for (int y = 28; y < terminal_win.height - 4; y++) {
        for (int x = 4; x < terminal_win.width - 20; x++) {
            int px = terminal_win.x + x;
            int py = terminal_win.y + y;
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                fb[py * pitch + px] = 0x000000;
            }
        }
    }

    for (int row = 0; row < TERM_ROWS; row++) {
        for (int col = 0; col < TERM_COLS; col++) {
            char c = text_buffer[row][col];
            if (c == '\0') break;
            draw_char(col, row, c, fb, pitch);
        }
    }

    int sb_x = terminal_win.width - 18;
    int sb_y1 = 28;
    int sb_y2 = terminal_win.height - 4;

    for (int y = sb_y1; y < sb_y2; y++) {
        for (int x = sb_x; x < sb_x + 14; x++) {
            int px = terminal_win.x + x;
            int py = terminal_win.y + y;
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                fb[py * pitch + px] = 0xC0C0C0;
            }
        }
    }

    // Up Arrow
    for (int y = sb_y1; y < sb_y1 + 14; y++) {
        for (int x = sb_x; x < sb_x + 14; x++) {
            int px = terminal_win.x + x;
            int py = terminal_win.y + y;
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                fb[py * pitch + px] = 0xC0C0C0;
            }
        }
    }
    fb[(terminal_win.y + sb_y1 + 6) * pitch + (terminal_win.x + sb_x + 7)] = 0x000000;
    fb[(terminal_win.y + sb_y1 + 7) * pitch + (terminal_win.x + sb_x + 6)] = 0x000000;
    fb[(terminal_win.y + sb_y1 + 7) * pitch + (terminal_win.x + sb_x + 7)] = 0x000000;
    fb[(terminal_win.y + sb_y1 + 7) * pitch + (terminal_win.x + sb_x + 8)] = 0x000000;

    // Down Arrow
    for (int y = sb_y2 - 14; y < sb_y2; y++) {
        for (int x = sb_x; x < sb_x + 14; x++) {
            int px = terminal_win.x + x;
            int py = terminal_win.y + y;
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                fb[py * pitch + px] = 0xC0C0C0;
            }
        }
    }
    fb[(terminal_win.y + sb_y2 - 8) * pitch + (terminal_win.x + sb_x + 6)] = 0x000000;
    fb[(terminal_win.y + sb_y2 - 8) * pitch + (terminal_win.x + sb_x + 7)] = 0x000000;
    fb[(terminal_win.y + sb_y2 - 8) * pitch + (terminal_win.x + sb_x + 8)] = 0x000000;
    fb[(terminal_win.y + sb_y2 - 7) * pitch + (terminal_win.x + sb_x + 7)] = 0x000000;

    // Thumb Handle
    int track_y1 = sb_y1 + 14;
    int track_y2 = sb_y2 - 14;
    int track_height = track_y2 - track_y1;
    int thumb_height = 24;
    int thumb_y1 = track_y1 + track_height - thumb_height;
    int thumb_y2 = thumb_y1 + thumb_height;
    if (thumb_y2 > track_y2) thumb_y2 = track_y2;

    for (int y = thumb_y1; y < thumb_y2; y++) {
        for (int x = sb_x + 1; x < sb_x + 13; x++) {
            int px = terminal_win.x + x;
            int py = terminal_win.y + y;
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                fb[py * pitch + px] = 0xC0C0C0;
            }
        }
    }
    for (int x = sb_x + 1; x < sb_x + 13; x++) {
        fb[(terminal_win.y + thumb_y1) * pitch + (terminal_win.x + x)] = 0xFFFFFF;
        fb[(terminal_win.y + thumb_y2 - 1) * pitch + (terminal_win.x + x)] = 0x404040;
    }
    for (int y = thumb_y1; y < thumb_y2; y++) {
        fb[(terminal_win.y + y) * pitch + (terminal_win.x + sb_x + 1)] = 0xFFFFFF;
        fb[(terminal_win.y + y) * pitch + (terminal_win.x + sb_x + 12)] = 0x404040;
    }
}
