#ifndef STRATA_SETTINGS_HTML_VIEW_H
#define STRATA_SETTINGS_HTML_VIEW_H

#include "html_view.h"
#include "../include/vbe.h"

static inline void strata_settings_render_html(
    const char *html_src,
    int wx, int wy, int ww, int wh,
    html_doc_t *out_doc
) {
    if (!html_src || !out_doc) return;
    html_parse(html_src, out_doc);
    html_render(out_doc, wx, wy, ww, wh);
    vbe_present_dirty();
}

static inline const char *strata_settings_click(
    const html_doc_t *doc,
    int mouse_x, int mouse_y
) {
    const html_box_t *hit = html_hit_test(doc, mouse_x, mouse_y);
    if (!hit) return 0;
    return hit->href[0] ? hit->href : 0;
}

#endif
