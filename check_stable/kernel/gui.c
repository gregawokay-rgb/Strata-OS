/* kernel/gui.c - GUI Compositor with Arrow Cursor */
#include "../include/gui.h"
#include "../include/vbe.h"
#include "../include/mouse.h"

#define WIDTH 1024
#define HEIGHT 768
#define CURSOR_SIZE 12

static int last_mx = 512;
static int last_my = 384;
static unsigned int saved_cursor_bg[CURSOR_SIZE][CURSOR_SIZE];
static int cursor_drawn = 0;

// Classic arrow cursor shape (1 = draw white, 0 = transparent)
static const char cursor_mask[CURSOR_SIZE][CURSOR_SIZE] = {
    {1,1,0,0,0,0,0,0,0,0,0,0},
    {1,1,1,0,0,0,0,0,0,0,0,0},
    {1,1,1,1,0,0,0,0,0,0,0,0},
    {1,1,1,1,1,0,0,0,0,0,0,0},
    {1,1,1,1,1,1,0,0,0,0,0,0},
    {1,1,1,1,1,1,1,0,0,0,0,0},
    {1,1,1,1,1,1,1,1,0,0,0,0},
    {1,1,1,1,1,1,0,0,0,0,0,0},
    {1,1,0,1,1,1,1,0,0,0,0,0},
    {1,0,0,0,1,1,1,1,0,0,0,0},
    {0,0,0,0,0,1,1,1,1,0,0,0},
    {0,0,0,0,0,0,1,1,1,0,0,0}
};

extern unsigned int vbe_getpixel(int x, int y);

static inline void serial_putchar(char c) {
    __asm__ volatile("outb %0, %1" : : "a"((unsigned char)c), "Nd"((unsigned short)0x3F8));
}

static void serial_print(const char* str) {
    while (*str) {
        serial_putchar(*str);
        str++;
    }
}

void gui_init(void) {
    serial_print("[GUI] Starting screen clear and desktop draw...\n");

    // 1. Draw desktop background
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            vbe_putpixel(x, y, 0x00104060);
        }
    }

    // 2. Draw taskbar
    for (int y = HEIGHT - 40; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            vbe_putpixel(x, y, 0x00C0C0C0);
        }
    }

    // 3. Draw Window
    int wx = 150, wy = 100, ww = 720, wh = 500;
    for (int y = wy; y < wy + wh; y++) {
        for (int x = wx; x < wx + ww; x++) {
            if (y < wy + 30) vbe_putpixel(x, y, 0x00000080); // Title bar
            else if (y == wy + 30 || y == wy + wh - 1 || x == wx || x == wx + ww - 1) vbe_putpixel(x, y, 0x00404040); // Border
            else vbe_putpixel(x, y, 0x00FFFFFF); // Window body (white canvas)
        }
    }
    serial_print("[GUI] Window frame drawn successfully!\n");
}

void gui_put_char(char c) {
    // Basic fallback character printer if needed
    (void)c;
}

void gui_draw_cursor(void) {
    int mx = get_mouse_x();
    int my = get_mouse_y();
    if (mx < 0) mx = 0;
    if (mx > WIDTH - CURSOR_SIZE) mx = WIDTH - CURSOR_SIZE;
    if (my < 0) my = 0;
    if (my > HEIGHT - CURSOR_SIZE) my = HEIGHT - CURSOR_SIZE;

    if (cursor_drawn && mx == last_mx && my == last_my) return;

    // 1. Restore exact background at previous position
    if (cursor_drawn) {
        for (int y = 0; y < CURSOR_SIZE; y++) {
            for (int x = 0; x < CURSOR_SIZE; x++) {
                vbe_putpixel(last_mx + x, last_my + y, saved_cursor_bg[y][x]);
            }
        }
    }

    // 2. Save background at new position
    for (int y = 0; y < CURSOR_SIZE; y++) {
        for (int x = 0; x < CURSOR_SIZE; x++) {
            saved_cursor_bg[y][x] = vbe_getpixel(mx + x, my + y);
        }
    }

    // 3. Draw arrow pointer cursor
    for (int y = 0; y < CURSOR_SIZE; y++) {
        for (int x = 0; x < CURSOR_SIZE; x++) {
            if (cursor_mask[y][x]) {
                vbe_putpixel(mx + x, my + y, 0x00FFFFFF); // White cursor body
            }
        }
    }

    last_mx = mx;
    last_my = my;
    cursor_drawn = 1;
}
