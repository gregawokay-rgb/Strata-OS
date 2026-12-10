#include "../include/window.h"

extern Window browser_win;

// Inside your taskbar window registration or rendering loop:
// Register browser window with the taskbar so its button/icon appears
void taskbar_register_browser(void) {
    // If your taskbar maintains an array of managed windows:
    // taskbar_add_window(&browser_win, "Browser", _binary_browser_icon_start);
}
