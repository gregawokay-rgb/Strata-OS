#include "html_view.h"
#include "fb.h"

void strata_render_html_page(const char *html_src, int win_x, int win_y, int win_w, int win_h) {
    static html_doc_t doc;
    html_parse(html_src, &doc);
    html_render(&doc, win_x, win_y, win_w, win_h);
    fb_present();
}
