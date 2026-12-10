#ifndef TERMINAL_H
#define TERMINAL_H

void terminal_init(void);
void terminal_print(const char *str);
void print_char(char c);
void terminal_redraw(void);
void terminal_scroll_up(void);
void terminal_scroll_down(void);
void terminal_set_scroll_pos(int pos_y, int sb_y1, int sb_y2);

#endif
