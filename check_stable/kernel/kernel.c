extern void shell_update_cursor(void);
/* kernel/kernel.c - Strata OS Main Kernel with Fast Event Loop */
#include "../include/idt.h"
#include "../include/keyboard.h"
#include "../include/mouse.h"

extern void vbe_init_with_addr(unsigned int fb_address);
extern void gui_init(void);
extern void shell_init(void);
extern void gui_draw_cursor(void);
extern char keyboard_read_char(void);
extern void shell_handle_char(char c);
extern void mouse_handler_main(void);

struct multiboot_info {
    unsigned int flags;
    unsigned int mem_lower;
    unsigned int mem_upper;
    unsigned int boot_device;
    unsigned int cmdline;
    unsigned int mods_count;
    unsigned int mods_addr;
    unsigned int syms[4];
    unsigned int mmap_length;
    unsigned int mmap_addr;
    unsigned int drives_length;
    unsigned int drives_addr;
    unsigned int config_table;
    unsigned int boot_loader_name;
    unsigned int apm_table;
    unsigned int vbe_control_info;
    unsigned int vbe_mode_info;
    unsigned short vbe_mode;
    unsigned short vbe_interface_seg;
    unsigned short vbe_interface_off;
    unsigned short vbe_interface_len;
    unsigned int framebuffer_addr_low;
    unsigned int framebuffer_addr_high;
    unsigned int framebuffer_pitch;
    unsigned int framebuffer_width;
    unsigned int framebuffer_height;
    unsigned char framebuffer_bpp;
    unsigned char framebuffer_type;
};

static inline void serial_putchar(char c) {
    __asm__ volatile("outb %0, %1" : : "a"((unsigned char)c), "Nd"((unsigned short)0x3F8));
}

static void serial_print(const char* str) {
    while (*str) {
        serial_putchar(*str);
        str++;
    }
}

void kernel_main(unsigned int magic, unsigned int mboot_ptr) {
    serial_print("[TRACE] Entering kernel_main with Multiboot...\n");

    unsigned int fb_address = 0xE0000000;

    if (magic == 0x2BADB002 && mboot_ptr != 0) {
        struct multiboot_info* mb = (struct multiboot_info*)mboot_ptr;
        if (mb->flags & (1 << 12)) {
            fb_address = mb->framebuffer_addr_low;
            serial_print("[TRACE] Found dynamic framebuffer address from bootloader!\n");
        }
    }

    idt_init();
    keyboard_init();
    mouse_init();

    vbe_init_with_addr(fb_address);
    gui_init();
    shell_init();

    serial_print("[TRACE] Entering fast main event loop...\n");

    while (1) {
        shell_update_cursor();
        // Poll mouse packets and draw cursor smoothly
        mouse_handler_main();
        gui_draw_cursor();

        // Poll keyboard instantly without artificial delays
        char c = keyboard_read_char();
        if (c != 0) {
            shell_handle_char(c);
        }
    }
}
