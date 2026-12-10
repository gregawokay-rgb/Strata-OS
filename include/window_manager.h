#ifndef WINDOW_MANAGER_H
#define WINDOW_MANAGER_H
#include "window.h"

void window_manager_init(void);
void window_manager_add(Window* win);
void window_manager_render_all(void);

#endif
