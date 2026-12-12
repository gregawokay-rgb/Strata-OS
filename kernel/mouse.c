#include <stdint.h>

extern uint32_t *vbe_get_framebuffer(void);
extern uint32_t vbe_get_pitch(void);

static inline void mouse_outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned char mouse_inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static void mouse_wait(unsigned char type) {
    unsigned int timeout = 100000;
    if (type == 0) {
        while (timeout--) {
            if ((mouse_inb(0x64) & 1) == 1) return;
        }
    } else {
        while (timeout--) {
            if ((mouse_inb(0x64) & 2) == 0) return;
        }
    }
}

static void mouse_write(unsigned char byte) {
    mouse_wait(1);
    mouse_outb(0x64, 0xD4);
    mouse_wait(1);
    mouse_outb(0x60, byte);
}

int mouse_x = 960;
int mouse_y = 540;
int mouse_left_button = 0;
static unsigned char mouse_cycle = 0;
static uint8_t mouse_bytes[3];

void mouse_init(void) {
    mouse_wait(1);
    mouse_outb(0x64, 0xA8);

    mouse_wait(1);
    mouse_outb(0x64, 0x20);
    mouse_wait(0);
    unsigned char status = mouse_inb(0x60) | 2;
    mouse_wait(1);
    mouse_outb(0x64, 0x60);
    mouse_wait(1);
    mouse_outb(0x60, status);

    mouse_write(0xF6);
    mouse_wait(0);
    mouse_inb(0x60);

    mouse_write(0xF4);
    mouse_wait(0);
    mouse_inb(0x60);
}

void poll_mouse(void) {
    int budget = 64;
    while (budget-- > 0 && (mouse_inb(0x64) & 0x01)) {
        unsigned char status = mouse_inb(0x64);
        if (!(status & 0x20)) break;

        unsigned char data = mouse_inb(0x60);
        if (mouse_cycle == 0) {
            if (data & 0x08) {
                mouse_bytes[0] = data;
                mouse_cycle++;
            }
        } else if (mouse_cycle == 1) {
            mouse_bytes[1] = data;
            mouse_cycle++;
        } else if (mouse_cycle == 2) {
            mouse_bytes[2] = data;
            mouse_cycle = 0;

            mouse_left_button = mouse_bytes[0] & 0x01;

            int dx = (int)(signed char)mouse_bytes[1];
            int dy = (int)(signed char)mouse_bytes[2];
            if (dx > 64) dx = 64;
            if (dx < -64) dx = -64;
            if (dy > 64) dy = 64;
            if (dy < -64) dy = -64;

            mouse_x += dx;
            mouse_y -= dy;

            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x > 1919) mouse_x = 1919;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y > 1079) mouse_y = 1079;
        }
    }
}

void mouse_handler_main(void) {
    poll_mouse();
    mouse_outb(0xA0, 0x20);
    mouse_outb(0x20, 0x20);
}

#define CURSOR_WIDTH  16
#define CURSOR_HEIGHT 16

const uint8_t mouse_cursor_bitmap[16][16] = {
    {1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
    {1,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0},
    {1,2,2,1,0,0,0,0,0,0,0,0,0,0,0,0},
    {1,2,2,2,1,0,0,0,0,0,0,0,0,0,0,0},
    {1,2,2,2,2,1,0,0,0,0,0,0,0,0,0,0},
    {1,2,2,2,2,2,1,0,0,0,0,0,0,0,0,0},
    {1,2,2,2,2,2,2,1,0,0,0,0,0,0,0,0},
    {1,2,2,2,2,2,2,2,1,0,0,0,0,0,0,0},
    {1,2,2,2,2,2,2,2,2,1,0,0,0,0,0,0},
    {1,2,2,2,2,2,1,1,1,1,1,0,0,0,0,0},
    {1,2,2,1,2,2,1,0,0,0,0,0,0,0,0,0},
    {1,2,1,0,1,2,2,1,0,0,0,0,0,0,0,0},
    {1,1,0,0,1,2,2,1,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,1,2,2,1,0,0,0,0,0,0,0},
    {0,0,0,0,0,1,2,2,1,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,0}
};

static int cursor_resize_mode = 0; /* 0=default, 1=horiz (<->), 2=vert (^/v), 3=diag */

void mouse_set_resize_mode(int mode) {
    cursor_resize_mode = mode;
}

static void draw_resize_glyph(uint32_t *fb, uint32_t pitch, int x, int y, int mode) {
    static const uint8_t horiz_arrow[11][15] = {
        {0,0,0,0,0,0,0,1,0,0,0,0,0,0,0},
        {0,0,0,0,0,0,1,1,1,0,0,0,0,0,0},
        {0,0,0,0,0,1,0,1,0,1,0,0,0,0,0},
        {0,0,0,0,1,0,0,1,0,0,1,0,0,0,0},
        {0,0,0,0,0,0,0,1,0,0,0,0,0,0,0},
        {0,0,0,0,0,0,0,1,0,0,0,0,0,0,0},
        {0,0,0,0,0,0,0,1,0,0,0,0,0,0,0},
        {0,0,0,0,1,0,0,1,0,0,1,0,0,0,0},
        {0,0,0,0,0,1,0,1,0,1,0,0,0,0,0},
        {0,0,0,0,0,0,1,1,1,0,0,0,0,0,0},
        {0,0,0,0,0,0,0,1,0,0,0,0,0,0,0}
    };
    (void)mode;
    for (int r = 0; r < 11; r++) {
        int py = y + r - 5;
        if (py < 0 || py >= 1080) continue;
        for (int c = 0; c < 15; c++) {
            if (!horiz_arrow[r][c]) continue;
            int px = x + c - 7;
            if (px < 0 || px >= 1920) continue;
            fb[py * pitch + px] = 0x00FFFFFFU;
        }
    }
}

void mouse_draw(void) {
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;

    uint32_t pitch = vbe_get_pitch();

    if (mouse_x < 0) mouse_x = 0;
    if (mouse_x > 1920 - CURSOR_WIDTH) mouse_x = 1920 - CURSOR_WIDTH;
    if (mouse_y < 0) mouse_y = 0;
    if (mouse_y > 1080 - CURSOR_HEIGHT) mouse_y = 1080 - CURSOR_HEIGHT;
    if (cursor_resize_mode != 0) {
        draw_resize_glyph(fb, pitch, mouse_x + 6, mouse_y + 6, cursor_resize_mode);
    }

    for (int row = 0; row < CURSOR_HEIGHT; row++) {
        for (int col = 0; col < CURSOR_WIDTH; col++) {
            uint8_t pixel = mouse_cursor_bitmap[row][col];
            if (pixel == 0) continue;

            int px = mouse_x + col;
            int py = mouse_y + row;
            if (px >= 0 && px < 1920 && py >= 0 && py < 1080) {
                if (pixel == 1) {
                    fb[py * pitch + px] = 0x000000;
                } else if (pixel == 2) {
                    fb[py * pitch + px] = 0xFFFFFF;
                }
            }
        }
    }
}

int get_mouse_x(void) {
    return mouse_x;
}

int get_mouse_y(void) {
    return mouse_y;
}
