#include <stddef.h>
#include <stdint.h>

extern uint32_t *vbe_get_framebuffer(void);
extern uint32_t vbe_get_pitch(void);
extern void vbe_copy_rect(int x, int y, int w, int h);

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

static volatile int mouse_polling = 0;

void poll_mouse(void) {
    if (mouse_polling) return;
    mouse_polling = 1;

    int budget = 256;
    while (budget-- > 0) {
        unsigned char status = mouse_inb(0x64);
        if ((status & 0x21) != 0x21) break;

        unsigned char data = mouse_inb(0x60);
        if (mouse_cycle == 0) {
            if (data & 0x08) {
                mouse_bytes[0] = data;
                mouse_cycle = 1;
            }
        } else if (mouse_cycle == 1) {
            mouse_bytes[1] = data;
            mouse_cycle = 2;
        } else if (mouse_cycle == 2) {
            mouse_bytes[2] = data;
            mouse_cycle = 0;

            mouse_left_button = mouse_bytes[0] & 0x01;

            int dx = (int)(int8_t)mouse_bytes[1];
            int dy = (int)(int8_t)mouse_bytes[2];

            mouse_x += dx;
            mouse_y -= dy;

            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x > 1919) mouse_x = 1919;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y > 1079) mouse_y = 1079;
        }
    }

    mouse_polling = 0;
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
        uint32_t *row = fb + ((size_t)py * (size_t)pitch);
        for (int c = 0; c < 15; c++) {
            if (!horiz_arrow[r][c]) continue;
            int px = x + c - 7;
            if (px >= 0 && px < 1920) {
                row[px] = 0xFFFFFFFFU;
            }
        }
    }
}

#define CURSOR_BOX_W 32
#define CURSOR_BOX_H 28

static uint32_t cursor_save_buf[CURSOR_BOX_W * CURSOR_BOX_H];
static int cursor_saved_x = -1;
static int cursor_saved_y = -1;
static int cursor_has_save = 0;

static void clamp_cursor_pos(void) {
    if (mouse_x < 0) mouse_x = 0;
    if (mouse_x > 1920 - CURSOR_WIDTH) mouse_x = 1920 - CURSOR_WIDTH;
    if (mouse_y < 0) mouse_y = 0;
    if (mouse_y > 1080 - CURSOR_HEIGHT) mouse_y = 1080 - CURSOR_HEIGHT;
}

static void cursor_box_rect(int cx, int cy, int *out_x, int *out_y, int *out_w, int *out_h) {
    int x0 = cx - 4;
    int y0 = cy - 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x0 > 1920 - CURSOR_BOX_W) x0 = 1920 - CURSOR_BOX_W;
    if (y0 > 1080 - CURSOR_BOX_H) y0 = 1080 - CURSOR_BOX_H;
    *out_x = x0;
    *out_y = y0;
    *out_w = CURSOR_BOX_W;
    *out_h = CURSOR_BOX_H;
}

static void restore_cursor_bg(uint32_t *fb, uint32_t pitch) {
    if (!cursor_has_save || cursor_saved_x < 0 || cursor_saved_y < 0) return;
    for (int dy = 0; dy < CURSOR_BOX_H; dy++) {
        int py = cursor_saved_y + dy;
        if (py < 0 || py >= 1080) continue;
        uint32_t *dst_row = fb + ((size_t)py * (size_t)pitch);
        const uint32_t *src_row = &cursor_save_buf[(size_t)dy * CURSOR_BOX_W];
        for (int dx = 0; dx < CURSOR_BOX_W; dx++) {
            int px = cursor_saved_x + dx;
            if (px >= 0 && px < 1920) {
                dst_row[px] = src_row[dx];
            }
        }
    }
    cursor_has_save = 0;
}

static void save_cursor_bg(uint32_t *fb, uint32_t pitch, int bx, int by) {
    for (int dy = 0; dy < CURSOR_BOX_H; dy++) {
        int py = by + dy;
        uint32_t *dst_row = &cursor_save_buf[(size_t)dy * CURSOR_BOX_W];
        if (py < 0 || py >= 1080) {
            for (int dx = 0; dx < CURSOR_BOX_W; dx++) dst_row[dx] = 0;
            continue;
        }
        const uint32_t *src_row = fb + ((size_t)py * (size_t)pitch);
        for (int dx = 0; dx < CURSOR_BOX_W; dx++) {
            int px = bx + dx;
            dst_row[dx] = (px >= 0 && px < 1920) ? src_row[px] : 0;
        }
    }
    cursor_saved_x = bx;
    cursor_saved_y = by;
    cursor_has_save = 1;
}

void mouse_draw(void) {
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;

    uint32_t pitch = vbe_get_pitch();
    clamp_cursor_pos();

    int bx, by, bw, bh;
    cursor_box_rect(mouse_x, mouse_y, &bx, &by, &bw, &bh);
    save_cursor_bg(fb, pitch, bx, by);
    (void)bw;
    (void)bh;

    if (cursor_resize_mode != 0) {
        draw_resize_glyph(fb, pitch, mouse_x + 6, mouse_y + 6, cursor_resize_mode);
    }

    for (int row = 0; row < CURSOR_HEIGHT; row++) {
        int py = mouse_y + row;
        if (py < 0 || py >= 1080) continue;
        uint32_t *dst_row = fb + ((size_t)py * (size_t)pitch);
        for (int col = 0; col < CURSOR_WIDTH; col++) {
            uint8_t pixel = mouse_cursor_bitmap[row][col];
            if (pixel == 0) continue;
            int px = mouse_x + col;
            if (px >= 0 && px < 1920) {
                dst_row[px] = (pixel == 1) ? 0xFF000000U : 0xFFFFFFFFU;
            }
        }
    }
}

void mouse_invalidate_save(void) {
    cursor_has_save = 0;
}

void mouse_update_fast(void) {
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int old_x = cursor_saved_x;
    int old_y = cursor_saved_y;
    int had_old = cursor_has_save;

    restore_cursor_bg(fb, pitch);
    mouse_draw();

    int nx, ny, nw, nh;
    cursor_box_rect(mouse_x, mouse_y, &nx, &ny, &nw, &nh);
    (void)nw;
    (void)nh;

    if (had_old && old_x >= 0 && old_y >= 0 && (old_x != nx || old_y != ny)) {
        vbe_copy_rect(old_x, old_y, CURSOR_BOX_W, CURSOR_BOX_H);
    }
    vbe_copy_rect(nx, ny, CURSOR_BOX_W, CURSOR_BOX_H);
}

int get_mouse_x(void) {
    return mouse_x;
}

int get_mouse_y(void) {
    return mouse_y;
}
