#include "../include/session.h"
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
#include "../include/memory.h"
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
extern void vbe_mark_dirty(int x, int y, int w, int h);
extern void vbe_swap_dirty(void);
extern uint32_t vbe_get_pitch(void);
extern void paging_init(unsigned int fb_addr);
extern void run_verbose_boot_sequence(void);
extern void shell_init(void);
extern void shell_handle_char(char c);
extern void terminal_redraw(void);
extern int terminal_handle_scrollbar_click(int mx, int my);
extern int terminal_handle_scrollbar_drag(int mx, int my, int mouse_down);
extern int browser_handle_scrollbar_click(int mx, int my);
extern int browser_handle_scrollbar_drag(int mx, int my, int mouse_down);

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
extern void mouse_update_fast(void);
extern void mouse_invalidate_save(void);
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

static int strata_recovery_flag = 0;

int strata_recovery_active(void) {
    return strata_recovery_flag;
}

static void strata_recovery_init(void) {
    /* Check if 'r' or 'R' is queued/pressed at boot for quick recovery */
    char k = get_last_keypress();
    if (k == 'r' || k == 'R') {
        strata_recovery_flag = 1;
    }
}

void kernel_main(unsigned int magic, void *mboot_info) {
    (void)magic;
    (void)mboot_info;

    __asm__ __volatile__("cli");
    idt_init();
    memory_init();

    run_verbose_boot_sequence();
    keyboard_init();
    mouse_init();
    strata_recovery_init();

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
    /* SOLID_COLOR_TEST_START */
    {
    }
    /* SOLID_COLOR_TEST_END */

    scheduler_init();
    process_init();
    terminal_init();
    session_init();
    acpi_init();
    syscall_init();
    notepad_pool_init();
    extern void strata_compat_init(void);
    fs_init();
    strata_compat_init();

    window_create(&terminal_win, 60, 60, 800, 500, "Strata OS Terminal");
    if (!strata_recovery_flag) {
        net_stack_init();
        usb_init();
    }
    terminal_win.visible = 1;
    window_create(&taskmgr_win, 450, 200, 500, 350, "Strata OS Task Manager");
    taskmgr_win.visible = 0;
    window_create(&filemanager_win, 150, 150, 600, 400, "Strata OS File Manager");
    filemanager_win.visible = 0;
    window_create(&settings_win, 250, 220, 520, 300, "Strata OS Settings");
    settings_win.visible = 0;
    window_create(&about_win, 350, 280, 420, 260, "About Strata OS");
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
    focused_win = &terminal_win;
    terminal_win.active = 1;

    for (int i = 0; i < total_windows; i++) {
        z_order[i] = i;
    }
    bring_to_front(0);

    shell_init();

    __asm__ __volatile__("sti");

    static int prev_mouse_left = 0;
    static int prev_mouse_x = -1;
    static int prev_mouse_y = -1;
    static int prev_locked = -1;
    static uint32_t frame_tick = 0;
    static uint32_t prev_blink_bucket = 999999u;
    static int needs_redraw = 1;
static int last_lock_sec = -1;
                mouse_invalidate_save();
    static window_t *dragged_win = 0;
    static window_t *resizing_win = 0;
    static int resize_edge = 0; /* 1=left, 2=right, 4=bottom */
    static int prev_resize_mode = 0;

    while (1) {
        poll_keyboard();
        poll_mouse();
        int hover_mode = 0;
        if (!session_is_locked() && !shutdown_dialog_is_open()) {
            for (int i = total_windows - 1; i >= 0; i--) {
                window_t *w = window_list[z_order[i]];
                if (!w || !w->visible || w->minimized || w->maximized) continue;
                int near_l = (mouse_x >= w->x - 4 && mouse_x <= w->x + 5 && mouse_y >= w->y && mouse_y <= w->y + w->height);
                int near_r = (mouse_x >= w->x + w->width - 5 && mouse_x <= w->x + w->width + 4 && mouse_y >= w->y && mouse_y <= w->y + w->height);
                int near_b = (mouse_y >= w->y + w->height - 5 && mouse_y <= w->y + w->height + 4 && mouse_x >= w->x && mouse_x <= w->x + w->width);
                if (near_l || near_r || near_b) {
                    hover_mode = (near_l || near_r) ? 1 : 2;
                    break;
                }
            }
        }
        extern void mouse_set_resize_mode(int mode);
        mouse_set_resize_mode(resizing_win ? 1 : hover_mode);
        if ((resizing_win ? 1 : hover_mode) != prev_resize_mode) {
            prev_resize_mode = (resizing_win ? 1 : hover_mode);
            needs_redraw = 1;
                mouse_invalidate_save();
        }
        net_poll();
        if ((frame_tick & 15u) == 0) {
            usb_poll();
        }

        frame_tick++;
        uint32_t blink_bucket = frame_tick / 18u;
        int cur_locked = session_is_locked() ? 1 : 0;
        if (cur_locked != prev_locked) {
            prev_locked = cur_locked;
            needs_redraw = 1;
                mouse_invalidate_save();
        }
        if (blink_bucket != prev_blink_bucket) {
            prev_blink_bucket = blink_bucket;
            if (!session_is_locked() && terminal_win.visible && !terminal_win.minimized) {
                needs_redraw = 1;
                mouse_invalidate_save();
            }
        }
        int cursor_only_move = 0;
        if (mouse_x != prev_mouse_x || mouse_y != prev_mouse_y) {
            prev_mouse_x = mouse_x;
            prev_mouse_y = mouse_y;
            cursor_only_move = 1;
        }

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
                needs_redraw = 1;
                mouse_invalidate_save();
            }
        }

        char key = get_last_keypress();
        if (key != 0) {
            needs_redraw = 1;
                mouse_invalidate_save();
            if (session_is_locked()) {
                session_handle_key(key);
                key = 0;
            }
        }
        if (key != 0 && !shutdown_dialog_is_open()) {
        unsigned char ukey = (unsigned char)key;
        if (ukey == 0x11 || ukey == 0x12 || ukey == 0x13 || ukey == 0x14) {
            int dir = (ukey == 0x12 || ukey == 0x14) ? 1 : -1;
            int cur_pos = -1;
            for (int i = 0; i < total_windows; i++) {
                if (window_list[z_order[i]] == focused_win) {
                    cur_pos = i;
                    break;
                }
            }
            for (int step = 1; step <= total_windows; step++) {
                int idx = (cur_pos + dir * step + total_windows * 4) % total_windows;
                int win_idx = z_order[idx];
                window_t *cand = window_list[win_idx];
                if (cand && cand->visible && !cand->minimized) {
                    bring_to_front(win_idx);
                    needs_redraw = 1;
                mouse_invalidate_save();
                    break;
                }
            }
            key = 0;
        }
    }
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

        if (clicked && session_is_locked()) {
            session_handle_click(mouse_x, mouse_y);
            needs_redraw = 1;
                mouse_invalidate_save();
        } else if (clicked && !session_is_locked() && (terminal_handle_scrollbar_click(mouse_x, mouse_y) || browser_handle_scrollbar_click(mouse_x, mouse_y))) {
            needs_redraw = 1;
                mouse_invalidate_save();
        } else if (clicked && !session_is_locked()) {
                mouse_invalidate_save();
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
                    int edge_hit = 0;
                    if (win->visible && !win->minimized && !win->maximized) {
                        if (mouse_x >= win->x - 4 && mouse_x <= win->x + 5 && mouse_y >= win->y && mouse_y <= win->y + win->height) edge_hit |= 1;
                        if (mouse_x >= win->x + win->width - 5 && mouse_x <= win->x + win->width + 4 && mouse_y >= win->y && mouse_y <= win->y + win->height) edge_hit |= 2;
                        if (mouse_y >= win->y + win->height - 5 && mouse_y <= win->y + win->height + 4 && mouse_x >= win->x && mouse_x <= win->x + win->width) edge_hit |= 4;
                    }
                    if (edge_hit && clicked) {
                        if (i < total_windows - 1) bring_to_front(win_idx);
                        resizing_win = win;
                        resize_edge = edge_hit;
                        dragged_win = 0;
                        needs_redraw = 1;
                mouse_invalidate_save();
                        break;
                    }
                    if (win->visible && !win->minimized && mouse_x >= win->x && mouse_x <= win->x + win->width &&
                        mouse_y >= win->y && mouse_y <= win->y + win->height) {

                        if (i < total_windows - 1) {
                            bring_to_front(win_idx);
                        }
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

                        int hit = window_hit_test(win, mouse_x, mouse_y);
                        if (hit == WIN_HIT_CLOSE) {
                            win->visible = 0;
                            win->dragging = 0;
                            win->pressed_btn = WIN_HIT_NONE;
                            if (dragged_win == win) dragged_win = 0;
                        } else if (hit == WIN_HIT_MAXIMIZE) {
                            if (win->maximized) {
                                win->x = win->prev_x;
                                win->y = win->prev_y;
                                win->width = win->prev_w;
                                win->height = win->prev_h;
                                win->maximized = 0;
                            } else {
                                win->prev_x = win->x;
                                win->prev_y = win->y;
                                win->prev_w = win->width;
                                win->prev_h = win->height;
                                win->x = 0;
                                win->y = 28;
                                win->width = 1920;
                                win->height = 1008;
                                win->maximized = 1;
                                win->dragging = 0;
                                if (dragged_win == win) dragged_win = 0;
                            }
                        } else if (hit == WIN_HIT_MINIMIZE) {
                            win->minimized = 1;
                            win->dragging = 0;
                            win->pressed_btn = WIN_HIT_NONE;
                            if (dragged_win == win) dragged_win = 0;
                        } else if (hit == WIN_HIT_TITLEBAR ||
                                   (mouse_y >= win->y && mouse_y < win->y + WIN_TITLEBAR_HEIGHT)) {
                            if (win->maximized) {
                                win->maximized = 0;
                                win->width = win->prev_w;
                                win->height = win->prev_h;
                                win->x = mouse_x - (win->width / 2);
                                win->y = 28;
                            }
                            window_begin_drag(win, mouse_x, mouse_y);
                            dragged_win = win;
                        }
                        needs_redraw = 1;
                mouse_invalidate_save();
                        break;
                    }
                }
                if (!handled && start_menu_is_open()) {
                    start_menu_close();
                    needs_redraw = 1;
                }
            }
        }

        if (!session_is_locked() && !shutdown_dialog_is_open()) {
            window_t *hovered_win = 0;
            int hovered_btn = WIN_HIT_NONE;
            for (int i = total_windows - 1; i >= 0; i--) {
                window_t *w = window_list[z_order[i]];
                if (!w || !w->visible || w->minimized) continue;
                int h = window_hit_test(w, mouse_x, mouse_y);
                if (h == WIN_HIT_CLOSE || h == WIN_HIT_MAXIMIZE || h == WIN_HIT_MINIMIZE) {
                    hovered_win = w;
                    hovered_btn = h;
                    break;
                }
                if (mouse_x >= w->x && mouse_x < w->x + w->width &&
                    mouse_y >= w->y && mouse_y < w->y + w->height) {
                    break;
                }
            }
            for (int i = 0; i < total_windows; i++) {
                window_t *w = window_list[i];
                if (!w) continue;
                int next_hover = (w == hovered_win) ? hovered_btn : WIN_HIT_NONE;
                if (w->hover_btn != next_hover) {
                    w->hover_btn = next_hover;
                    needs_redraw = 1;
                mouse_invalidate_save();
                }
            }
        }

        if (resizing_win && !shutdown_dialog_is_open()) {
            if (mouse_left_button) {
                if (resize_edge & 2) {
                    int nw = mouse_x - resizing_win->x;
                    if (nw < 240) nw = 240;
                    if (resizing_win->x + nw > 1920) nw = 1920 - resizing_win->x;
                    resizing_win->width = nw;
                }
                if (resize_edge & 1) {
                    int right_edge = resizing_win->x + resizing_win->width;
                    int nx = mouse_x;
                    if (nx < 0) nx = 0;
                    if (right_edge - nx < 240) nx = right_edge - 240;
                    resizing_win->x = nx;
                    resizing_win->width = right_edge - nx;
                }
                if (resize_edge & 4) {
                    int nh = mouse_y - resizing_win->y;
                    if (nh < 140) nh = 140;
                    if (resizing_win->y + nh > 1036) nh = 1036 - resizing_win->y;
                    resizing_win->height = nh;
                }
                needs_redraw = 1;
                mouse_invalidate_save();
            } else {
                resizing_win = 0;
                resize_edge = 0;
            }
        }
        if (dragged_win && !shutdown_dialog_is_open()) {
            if (mouse_left_button) {
                window_update_drag(dragged_win, mouse_x, mouse_y, 1920, 1080, 0, 45);
                if (dragged_win->x + dragged_win->width < 50) dragged_win->x = 50 - dragged_win->width;
                if (dragged_win->x > 1870) dragged_win->x = 1870;
                needs_redraw = 1;
                mouse_invalidate_save();
            } else {
                window_end_drag(dragged_win);
                dragged_win = 0;
            }
        }

        int scrollbar_dirty_redraw = 0;
        if (!session_is_locked()) {
            if (terminal_handle_scrollbar_drag(mouse_x, mouse_y, mouse_left_button)) {
                vbe_mark_dirty(terminal_win.x - 4, terminal_win.y - 4,
                               terminal_win.width + 8, terminal_win.height + 8);
                needs_redraw = 1;
                scrollbar_dirty_redraw = 1;
                mouse_invalidate_save();
            } else if (browser_handle_scrollbar_drag(mouse_x, mouse_y, mouse_left_button)) {
                vbe_mark_dirty(browser_win.x - 4, browser_win.y - 4,
                               browser_win.width + 8, browser_win.height + 8);
                needs_redraw = 1;
                scrollbar_dirty_redraw = 1;
                mouse_invalidate_save();
            }
        }
        prev_mouse_left = mouse_left_button;

        if (session_is_locked()) {
        extern void rtc_get_time(int *hours, int *minutes, int *seconds);
        int lock_h = 0, lock_m = 0, lock_s = 0;
        rtc_get_time(&lock_h, &lock_m, &lock_s);
        if (lock_s != last_lock_sec) {
            last_lock_sec = lock_s;
            needs_redraw = 1;
        }
    } else {
        last_lock_sec = -1;
    }

    if (needs_redraw) {
                if (!session_is_locked()) {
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
                }
                session_draw_overlay();
            mouse_draw();
            if (scrollbar_dirty_redraw) {
                vbe_swap_dirty();
            } else {
                vbe_swap_buffers();
            }
            needs_redraw = 0;
            } else if (cursor_only_move && !dragged_win && !resizing_win && !mouse_left_button) {
                mouse_update_fast();
            } else {
                __asm__ volatile("pause");
            }
    }
    }

void bring_to_front_ptr(Window *target) {
    if (!target) return;
    for (int i = 0; i < total_windows; i++) {
        if (window_list[i] == target) {
            bring_to_front(i);
            return;
        }
    }
}
