#ifndef WINDOW_H
#define WINDOW_H

#define WIN_TITLEBAR_HEIGHT 32

typedef enum {
    WIN_HIT_NONE = 0,
    WIN_HIT_TITLEBAR,
    WIN_HIT_MINIMIZE,
    WIN_HIT_MAXIMIZE,
    WIN_HIT_CLOSE
} WindowHitArea;

typedef struct {
    int x;
    int y;
    int width;
    int height;
    int prev_x;
    int prev_y;
    int prev_w;
    int prev_h;
    int visible;
    int active;
    int minimized;
    int maximized;
    int dragging;
    int drag_off_x;
    int drag_off_y;
    int hover_btn;
    int pressed_btn;
    char title[32];
} Window;

void window_create(Window *win, int x, int y, int width, int height, const char *title);
void window_blit(Window *win);
int window_hit_test(const Window *win, int px, int py);
void window_begin_drag(Window *win, int px, int py);
void window_update_drag(Window *win, int px, int py, int screen_w, int screen_h, int top_bound, int bottom_bound);
void window_end_drag(Window *win);
void window_toggle_maximize(Window *win, int screen_w, int usable_h);

#endif
