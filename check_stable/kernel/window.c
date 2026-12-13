/* kernel/window.c - Window Manager Implementation */
#include "../include/window.h"
#include "../include/vga.h"

void window_create(Window* win, int x, int y, int w, int h, const char* title) {
    win->x = x;
    win->y = y;
    win->width = w;
    win->height = h;
    for(int i=0; i<32; i++) {
        win->title[i] = title[i];
        if(title[i] == '\0') break;
    }
}

void window_draw(Window* win) {
    vga_writestring("[WIN] Drawing window: ");
    vga_writestring(win->title);
    vga_writestring("\n");
}
