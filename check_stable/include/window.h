#ifndef WINDOW_H
#define WINDOW_H

typedef struct {
    int x, y, width, height;
    char title[32];
} Window;

void window_create(Window* win, int x, int y, int w, int h, const char* title);
void window_draw(Window* win);

#endif
