/* kernel/mouse.c - Strata OS Mouse Driver & State Manager */
#include "../include/window.h"

extern void vbe_putpixel(int x, int y, unsigned int color);

static int mouse_x = 512;
static int mouse_y = 384;

// Standard 12x19 arrow cursor bitmap (1 = Black Border, 2 = White Fill, 0 = Transparent)
static const unsigned char cursor_bitmap[19][12] = {
    {1,1,0,0,0,0,0,0,0,0,0,0},
    {1,2,1,0,0,0,0,0,0,0,0,0},
    {1,2,2,1,0,0,0,0,0,0,0,0},
    {1,2,2,2,1,0,0,0,0,0,0,0},
    {1,2,2,2,2,1,0,0,0,0,0,0},
    {1,2,2,2,2,2,1,0,0,0,0,0},
    {1,2,2,2,2,2,2,1,0,0,0,0},
    {1,2,2,2,2,2,2,2,1,0,0,0},
    {1,2,2,2,2,2,2,2,2,1,0,0},
    {1,2,2,2,2,2,1,1,1,1,1,0},
    {1,2,2,1,2,2,1,0,0,0,0,0},
    {1,2,1,0,1,2,2,1,0,0,0,0},
    {1,1,0,0,1,2,2,1,0,0,0,0},
    {0,0,0,0,0,1,2,2,1,0,0,0},
    {0,0,0,0,0,1,2,2,1,0,0,0},
    {0,0,0,0,0,0,1,1,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,0,0}
};

void mouse_init(void) {
    mouse_x = 512;
    mouse_y = 384;
}

void mouse_handler_main(void) {
    // Placeholder for packet parsing interrupt handling
}

int get_mouse_x(void) {
    return mouse_x;
}

int get_mouse_y(void) {
    return mouse_y;
}

void draw_mouse_cursor(int pos_x, int pos_y) {
    for (int row = 0; row < 19; row++) {
        for (int col = 0; col < 12; col++) {
            unsigned char pixel_type = cursor_bitmap[row][col];
            if (pixel_type == 1) {
                vbe_putpixel(pos_x + col, pos_y + row, 0x00000000); // Black outline
            } else if (pixel_type == 2) {
                vbe_putpixel(pos_x + col, pos_y + row, 0x00FFFFFF); // White fill
            }
        }
    }
}
