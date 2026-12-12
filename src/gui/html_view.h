#ifndef STRATA_HTML_VIEW_H
#define STRATA_HTML_VIEW_H

#include <stdint.h>

typedef enum {
    HTML_TEXT = 0,
    HTML_H1,
    HTML_P,
    HTML_DIV,
    HTML_BUTTON,
    HTML_A,
    HTML_BR
} html_tag_t;

typedef struct {
    html_tag_t tag;
    char       text[128];
    char       href[128];
    uint32_t   fg_color;
    uint32_t   bg_color;
    int        has_bg;
    int        x, y, w, h;
} html_box_t;

#define HTML_MAX_BOXES 128

typedef struct {
    html_box_t boxes[HTML_MAX_BOXES];
    int        count;
} html_doc_t;

void html_parse(const char *src, html_doc_t *out);
void html_render(html_doc_t *doc, int view_x, int view_y, int view_w, int view_h);
const html_box_t *html_hit_test(const html_doc_t *doc, int mouse_x, int mouse_y);

#endif
