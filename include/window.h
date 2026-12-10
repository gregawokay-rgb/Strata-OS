#ifndef WINDOW_H
#define WINDOW_H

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
    char title[32];
} Window;

void window_create(Window *win, int x, int y, int width, int height, const char *title);
void window_blit(Window *win);

#endif
