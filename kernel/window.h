#ifndef WINDOW_H
#define WINDOW_H

void window_create(int x, int y, int w, int h, const char *title);
void window_blit(void);
void window_render_to_surface(void);
void window_get_smart_position(int width, int height, int *out_x, int *out_y);

#endif
