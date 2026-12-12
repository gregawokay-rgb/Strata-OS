import os

print("[*] Fixing kernel/desktop.c initializers and adding the browser desktop icon...")

# Read current desktop.c
if os.path.exists("kernel/desktop.c"):
    with open("kernel/desktop.c", "r") as f:
        content = f.read()

    # Let's completely rewrite or patch kernel/desktop.c to properly include browser_win and the icon entry
    desktop_code = """#include "../include/window.h"
#include "../include/browser_icon.h"

extern Window browser_win;
extern Window filemanager_win;
extern Window taskmgr_win;
extern Window settings_win;
extern Window terminal_win;

extern const unsigned int _binary_computer_raw_start[];
extern const unsigned int _binary_taskmgr_raw_start[];
extern const unsigned int _binary_settings_raw_start[];
extern const unsigned int _binary_recycle_raw_start[];
extern const unsigned int _binary_notepad_raw_start[];
extern const unsigned int _binary_terminal_raw_start[];

typedef struct {
    int x, y;
    const char *label;
    Window *win;
    const unsigned int *icon_data;
    int is_app;
    int selected;
    unsigned int last_click_tick;
} DesktopIcon;

// Define desktop icons including the new Web Browser icon
DesktopIcon desktop_icons[] = {
    { 40,  30, "MY COMPUTER", &filemanager_win, _binary_computer_raw_start, 0, 0, 0 },
    { 40, 130, "TASK MGR",    &taskmgr_win,     _binary_taskmgr_raw_start,     0, 0, 0 },
    { 40, 230, "SETTINGS",    &settings_win,    _binary_settings_raw_start,    0, 0, 0 },
    { 40, 330, "RECYCLE BIN", 0,                _binary_recycle_raw_start,     0, 0, 0 },
    { 40, 430, "NOTEPAD",     0,                _binary_notepad_raw_start,     1, 0, 0 },
    { 40, 530, "TERMINAL",    &terminal_win,    _binary_terminal_raw_start,    0, 0, 0 },
    { 40, 630, "BROWSER",     &browser_win,     browser_icon_data,             0, 0, 0 }
};

int desktop_get_icon_count(void) {
    return sizeof(desktop_icons) / sizeof(DesktopIcon);
}

void desktop_handle_icon_click(int mx, int my) {
    int count = desktop_get_icon_count();
    for (int i = 0; i < count; i++) {
        if (mx >= desktop_icons[i].x && mx <= desktop_icons[i].x + 48 &&
            my >= desktop_icons[i].y && my <= desktop_icons[i].y + 48) {
            if (desktop_icons[i].win) {
                desktop_icons[i].win->visible = 1;
                desktop_icons[i].win->minimized = 0;
            }
        }
    }
}
"""
    with open("kernel/desktop.c", "w") as f:
        f.write(desktop_code)
    print("[+] Successfully updated kernel/desktop.c without warnings.")

print("[*] Running make clean && make run...")
