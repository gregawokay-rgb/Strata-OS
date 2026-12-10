#ifndef GUI_H
#define GUI_H

void gui_init(void);
void gui_draw_desktop(void);
void gui_draw_window(int x, int y, int w, int h, const char* title);
void gui_draw_cursor(void);
void gui_put_char(char c);

#endif
