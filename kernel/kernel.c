#include <stdint.h>
#include "../include/window.h"
#include "../include/terminal.h"
#include "../include/background.h"
#include "../include/shell.h"
#include "../include/scheduler.h"
#include "../include/sound.h"
#include "../include/paging.h"
#include "../include/usermode.h"
#include "../include/process.h"
#include "../include/fs.h"
#include "../include/net.h"
#include "../include/acpi.h"

typedef Window window_t;

#define PORT 0x3F8

static inline void outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outw(unsigned short port, unsigned short val) {
    __asm__ __volatile__("outw %0, %1" : : "a"(val), "Nd"(port));
}

static inline void outl(unsigned short port, unsigned int value) {
    __asm__ __volatile__("outl %0, %1" : : "a"(value), "Nd"(port));
}

static inline unsigned int inl(unsigned short port) {
    unsigned int ret;
    __asm__ __volatile__("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

#define VBE_DISPI_IOPORT_INDEX 0x01CE
#define VBE_DISPI_IOPORT_DATA  0x01CF
#define VBE_DISPI_INDEX_XRES   1
#define VBE_DISPI_INDEX_YRES   2
#define VBE_DISPI_INDEX_BPP    3
#define VBE_DISPI_INDEX_ENABLE 4
#define VBE_DISPI_ENABLED      0x01
#define VBE_DISPI_LFB_ENABLED  0x40

#define PCI_CONFIG_ADDRESS     0x0CF8
#define PCI_CONFIG_DATA        0x0CFC

extern void vbe_set_framebuffer(unsigned int addr);
extern uint32_t *vbe_get_framebuffer(void);
extern void vbe_swap_buffers(void);
extern uint32_t vbe_get_pitch(void);
extern void paging_init(unsigned int fb_addr);
extern void run_verbose_boot_sequence(void);
extern void shell_init(void);
extern void shell_handle_char(char c);
extern void terminal_redraw(void);
extern void taskbar_draw(void);
extern void taskbar_handle_click(int mx, int my);
extern void start_menu_toggle(void);
extern int start_menu_is_open(void);
extern void start_menu_close(void);
extern void start_menu_draw(void);
extern void start_menu_handle_click(int mx, int my);
extern int shutdown_dialog_is_open(void);
extern void shutdown_dialog_handle_click(int mx, int my);
extern void shutdown_dialog_draw(void);
extern void taskmanager_draw(void);
extern void taskmanager_handle_click(int mx, int my);
extern void notepad_pool_init(void);
extern window_t* notepad_spawn(const char *filename, const char *content);
extern void notepad_handle_key_for_window(window_t *win, char c);
extern void notepad_draw_instance(window_t *win);
extern void about_draw(void);
extern void filemanager_draw(void);
extern void filemanager_handle_click(int mx, int my);
extern void filemanager_handle_key(char c);
extern void settings_draw(void);
extern void settings_handle_click(int mx, int my);
extern void mouse_draw(void);
extern void desktop_draw_icons(void);
extern window_t* desktop_update_dragging(int mouse_x, int mouse_y, int mouse_down);
extern void idt_init(void);
extern void keyboard_init(void);
extern void mouse_init(void);
extern void poll_keyboard(void);
extern char get_last_keypress(void);
extern void poll_mouse(void);
extern int mouse_x, mouse_y, mouse_left_button;
extern void virtio_net_driver_init(void);
extern void usb_init(void);
extern void usb_poll(void);

extern window_t browser_win;
extern void browser_init(void);
extern void browser_handle_input(char c);
extern void browser_render_content(void);
extern void browser_handle_click(int mx, int my);

window_t terminal_win;
window_t taskmgr_win;
window_t filemanager_win;
window_t settings_win;
window_t about_win;

#define MAX_WINDOWS 16
window_t *window_list[MAX_WINDOWS];
int z_order[MAX_WINDOWS];
window_t *focused_win = 0;
int total_windows = 6;

void register_window(window_t *win) {
    if (total_windows < MAX_WINDOWS) {
        window_list[total_windows] = win;
        z_order[total_windows] = total_windows;
        total_windows++;
    }
}

void bring_to_front(int win_idx) {
    int pos = -1;
    for (int i = 0; i < total_windows; i++) {
        if (z_order[i] == win_idx) {
            pos = i;
            break;
        }
    }
    if (pos != -1 && pos < total_windows - 1) {
        for (int i = pos; i < total_windows - 1; i++) {
            z_order[i] = z_order[i + 1];
        }
        z_order[total_windows - 1] = win_idx;
    }
    focused_win = window_list[win_idx];
    for (int i = 0; i < total_windows; i++) {
        window_list[i]->active = (window_list[i] == focused_win);
    }
}

extern unsigned int pci_read_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset);
extern void pci_write_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset, unsigned int value);

void kernel_main(unsigned int magic, void *mboot_info) {
    (void)magic;
    (void)mboot_info;

    run_verbose_boot_sequence();

    __asm__ __volatile__("cli");

    idt_init();
    keyboard_init();
    mouse_init();

    unsigned int fb_addr = 0xE0000000;
    int found = 0;
    for (unsigned char bus = 0; bus < 32; bus++) {
        for (unsigned char slot = 0; slot < 32; slot++) {
            unsigned int vendor_id = pci_read_config(bus, slot, 0, 0);
            if (vendor_id == 0xFFFFFFFF || vendor_id == 0x00000000) {
                continue;
            }
            if (vendor_id == 0x11111234) {
                unsigned int bar0 = pci_read_config(bus, slot, 0, 0x10);
                unsigned int cmd = pci_read_config(bus, slot, 0, 0x04);
                pci_write_config(bus, slot, 0, 0x04, cmd | 0x07);
                if (bar0 != 0 && bar0 != 0xFFFFFFFF) {
                    fb_addr = bar0 & 0xFFFFFFF0;
                    found = 1;
                    break;
                }
            }
        }
        if (found) break;
    }

    paging_init(fb_addr);
    vbe_set_framebuffer(fb_addr);

    outw(VBE_DISPI_IOPORT_INDEX, VBE_DISPI_INDEX_ENABLE);
    outw(VBE_DISPI_IOPORT_DATA, 0);
    outw(VBE_DISPI_IOPORT_INDEX, VBE_DISPI_INDEX_XRES);
    outw(VBE_DISPI_IOPORT_DATA, 1920);
    outw(VBE_DISPI_IOPORT_INDEX, VBE_DISPI_INDEX_YRES);
    outw(VBE_DISPI_IOPORT_DATA, 1080);
    outw(VBE_DISPI_IOPORT_INDEX, VBE_DISPI_INDEX_BPP);
    outw(VBE_DISPI_IOPORT_DATA, 32);
    outw(VBE_DISPI_IOPORT_INDEX, VBE_DISPI_INDEX_ENABLE);
    outw(VBE_DISPI_IOPORT_DATA, VBE_DISPI_ENABLED | VBE_DISPI_LFB_ENABLED);

    scheduler_init();
    terminal_init();
    acpi_init(); // Run ACPI scan after paging & terminal are ready
    syscall_init();
    notepad_pool_init();
    fs_init();

    window_create(&terminal_win, 60, 60, 800, 500, "STRATA OS TERMINAL");
    net_stack_init();
    usb_init();
    terminal_win.visible = 1;
    window_create(&taskmgr_win, 450, 200, 500, 350, "STRATA TASK MANAGER");
    taskmgr_win.visible = 0;
    window_create(&filemanager_win, 150, 150, 600, 400, "FILE MANAGER - C:\\");
    filemanager_win.visible = 0;
    window_create(&settings_win, 250, 220, 520, 300, "SETTINGS");
    settings_win.visible = 0;
    window_create(&about_win, 350, 280, 420, 260, "ABOUT STRATA OS");
    about_win.visible = 0;

    browser_init();
    browser_win.visible = 0;

    window_list[0] = &terminal_win;
    window_list[1] = &taskmgr_win;
    window_list[2] = &filemanager_win;
    window_list[3] = &settings_win;
    window_list[4] = &about_win;
    window_list[5] = &browser_win;
    total_windows = 6;

    for (int i = 0; i < total_windows; i++) {
        z_order[i] = i;
    }
    bring_to_front(0);

    shell_init();

    __asm__ __volatile__("sti");

    static int prev_mouse_left = 0;
    static window_t *dragged_win = 0;
    static int drag_offset_x = 0;
    static int drag_offset_y = 0;

    while (1) {
        poll_keyboard();
        poll_mouse();
        net_poll();
        usb_poll();

        if (!shutdown_dialog_is_open() && mouse_x >= 0 && mouse_x <= 1920 && mouse_y >= 0 && mouse_y <= 1080) {
            window_t *clicked_icon_win = desktop_update_dragging(mouse_x, mouse_y, mouse_left_button);
            if (clicked_icon_win && total_windows < MAX_WINDOWS) {
                int found_in_list = 0;
                for (int i = 0; i < total_windows; i++) {
                    if (window_list[i] == clicked_icon_win) {
                        found_in_list = 1;
                        bring_to_front(i);
                        break;
                    }
                }
                if (!found_in_list) {
                    register_window(clicked_icon_win);
                    bring_to_front(total_windows - 1);
                }
                clicked_icon_win->minimized = 0;
                clicked_icon_win->visible = 1;
            }
        }

        char key = get_last_keypress();
        if (key != 0 && !shutdown_dialog_is_open()) {
            if (focused_win && focused_win->visible) {
                if (focused_win == &terminal_win) {
                    shell_handle_char(key);
                } else if (focused_win == &filemanager_win) {
                    filemanager_handle_key(key);
                } else if (focused_win == &browser_win) {
                    browser_handle_input(key);
                } else {
                    notepad_handle_key_for_window(focused_win, key);
                }
            }
        }

        int clicked = (mouse_left_button && !prev_mouse_left);

        if (clicked) {
            if (shutdown_dialog_is_open()) {
                shutdown_dialog_handle_click(mouse_x, mouse_y);
            } else if (mouse_y < 28) {
                taskbar_handle_click(mouse_x, mouse_y);
            } else if (start_menu_is_open()) {
                start_menu_handle_click(mouse_x, mouse_y);
                start_menu_close();
            } else if (mouse_y >= 1036) {
                taskbar_handle_click(mouse_x, mouse_y);
            } else {
                int handled = 0;
                for (int i = total_windows - 1; i >= 0; i--) {
                    int win_idx = z_order[i];
                    window_t *win = window_list[win_idx];
                    if (win->visible && !win->minimized && mouse_x >= win->x && mouse_x <= win->x + win->width &&
                        mouse_y >= win->y && mouse_y <= win->y + win->height) {

                        bring_to_front(win_idx);
                        handled = 1;

                        if (win == &filemanager_win) {
                            filemanager_handle_click(mouse_x, mouse_y);
                        } else if (win == &settings_win) {
                            settings_handle_click(mouse_x, mouse_y);
                        } else if (win == &taskmgr_win) {
                            taskmanager_handle_click(mouse_x, mouse_y);
                        } else if (win == &browser_win) {
                            browser_handle_click(mouse_x, mouse_y);
                        }

                        int close_x1 = win->width - 20, close_x2 = win->width - 4;
                        int max_x1   = win->width - 38, max_x2   = win->width - 22;
                        int min_x1   = win->width - 56, min_x2   = win->width - 40;
                        int btn_y1   = 4,               btn_y2   = 20;

                        if (mouse_x >= win->x + close_x1 && mouse_x <= win->x + close_x2 &&
                            mouse_y >= win->y + btn_y1 && mouse_y <= win->y + btn_y2) {
                            win->visible = 0;
                            dragged_win = 0;
                        } else if (mouse_x >= win->x + max_x1 && mouse_x <= win->x + max_x2 &&
                                   mouse_y >= win->y + btn_y1 && mouse_y <= win->y + btn_y2) {
                            if (win->maximized) {
                                win->x = win->prev_x; win->y = win->prev_y;
                                win->width = win->prev_w; win->height = win->prev_h;
                                win->maximized = 0;
                            } else {
                                win->prev_x = win->x; win->prev_y = win->y;
                                win->prev_w = win->width; win->prev_h = win->height;
                                win->x = 0; win->y = 0; win->width = 1920; win->height = 1040;
                                win->maximized = 1;
                            }
                        } else if (mouse_x >= win->x + min_x1 && mouse_x <= win->x + min_x2 &&
                                   mouse_y >= win->y + btn_y1 && mouse_y <= win->y + btn_y2) {
                            win->minimized = 1;
                            dragged_win = 0;
                        } else if (mouse_y >= win->y && mouse_y <= win->y + 25) {
                            if (win->maximized) {
                                win->maximized = 0;
                                win->width = win->prev_w; win->height = win->prev_h;
                                win->x = mouse_x - (win->width / 2);
                                win->y = win->prev_y;
                            }
                            dragged_win = win;
                            drag_offset_x = mouse_x - win->x;
                            drag_offset_y = mouse_y - win->y;
                        }
                        break;
                    }
                }
                if (!handled && start_menu_is_open()) {
                    start_menu_close();
                }
            }
        }

        if (dragged_win && !shutdown_dialog_is_open()) {
            if (mouse_left_button) {
                dragged_win->x = mouse_x - drag_offset_x;
                dragged_win->y = mouse_y - drag_offset_y;

                if (dragged_win->x + dragged_win->width < 50) dragged_win->x = 50 - dragged_win->width;
                if (dragged_win->x > 1870) dragged_win->x = 1870;
                if (dragged_win->y < 0) dragged_win->y = 0;
                if (dragged_win->y > 1035) dragged_win->y = 1035;
            } else {
                dragged_win = 0;
            }
        }

        prev_mouse_left = mouse_left_button;

        render_linux_wallpaper();
        desktop_draw_icons();

        for (int i = 0; i < total_windows; i++) {
            int win_idx = z_order[i];
            window_t *win = window_list[win_idx];
            if (win->visible && !win->minimized) {
                window_blit(win);
                if (win == &terminal_win) terminal_redraw();
                else if (win == &taskmgr_win) taskmanager_draw();
                else if (win == &filemanager_win) filemanager_draw();
                else if (win == &settings_win) settings_draw();
                else if (win == &about_win) about_draw();
                else if (win == &browser_win) {
                    browser_render_content();
                } else {
                    notepad_draw_instance(win);
                }
            }
        }

        taskbar_draw();
        start_menu_draw();
        shutdown_dialog_draw();
        mouse_draw();

        vbe_swap_buffers();
    }
}
