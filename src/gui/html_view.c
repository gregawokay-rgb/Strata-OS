#include "html_view.h"
#include "../include/vbe.h"

static void backbuf_fill_rect(int x, int y, int w, int h, uint32_t color) {
    uint32_t *fb = vbe_get_framebuffer();
    uint32_t pitch = vbe_get_pitch();
    if (!fb || pitch == 0) return;

    int x0 = (x < 0) ? 0 : x;
    int y0 = (y < 0) ? 0 : y;
    int x1 = (x + w > 1920) ? 1920 : (x + w);
    int y1 = (y + h > 1080) ? 1080 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;

    uint32_t px = 0xFF000000U | (color & 0x00FFFFFFU);
    for (int row = y0; row < y1; row++) {
        uint32_t *dst = fb + (size_t)row * (size_t)pitch + (size_t)x0;
        for (int col = 0; col < (x1 - x0); col++) {
            dst[col] = px;
        }
    }
}

static void draw_box_border(int x, int y, int w, int h, uint32_t color) {
    if (w < 2 || h < 2) return;
    backbuf_fill_rect(x, y, w, 1, color);
    backbuf_fill_rect(x, y + h - 1, w, 1, color);
    backbuf_fill_rect(x, y, 1, h, color);
    backbuf_fill_rect(x + w - 1, y, 1, h, color);
}

static int str_eq_ci(const char *a, const char *b, int len) {
    for (int i = 0; i < len; i++) {
        char ca = a[i], cb = b[i];
        if (!ca || !cb) return 0;
        if (ca >= 'A' && ca <= 'Z') ca += 'a' - 'A';
        if (cb >= 'A' && cb <= 'Z') cb += 'a' - 'A';
        if (ca != cb) return 0;
    }
    return b[len] == '\0';
}

static int parse_hex_color(const char *s, uint32_t *out_color) {
    if (!s || s[0] != '#') return 0;
    uint32_t val = 0;
    for (int i = 1; i <= 6; i++) {
        char c = s[i];
        uint32_t d = 0;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') d = 10u + (uint32_t)(c - 'a');
        else if (c >= 'A' && c <= 'F') d = 10u + (uint32_t)(c - 'A');
        else return 0;
        val = (val << 4) | d;
    }
    *out_color = val;
    return 1;
}

static void copy_bounded(char *dst, int cap, const char *src, int len) {
    if (cap <= 0) return;
    int n = (len < cap - 1) ? len : (cap - 1);
    for (int i = 0; i < n; i++) dst[i] = src[i];
    dst[n] = '\0';
}

void html_parse(const char *src, html_doc_t *out) {
    out->count = 0;
    if (!src) return;

    const char *p = src;
    while (*p && out->count < HTML_MAX_BOXES) {
        if (*p == '<') {
            p++;
            int is_close = 0;
            if (*p == '/') { is_close = 1; p++; }

            const char *tag_start = p;
            while (*p && *p != '>' && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
                p++;
            }
            int tag_len = (int)(p - tag_start);

            char href_buf[128] = {0};
            uint32_t bg = 0;
            int has_bg = 0;

            while (*p && *p != '>') {
                if (str_eq_ci(p, "href=", 5)) {
                    p += 5;
                    char q = (*p == '"' || *p == '\'') ? *p++ : 0;
                    const char *vs = p;
                    while (*p && *p != '>' && (q ? *p != q : (*p != ' ' && *p != '\t'))) p++;
                    copy_bounded(href_buf, sizeof(href_buf), vs, (int)(p - vs));
                    if (q && *p == q) p++;
                } else if (str_eq_ci(p, "bgcolor=", 8)) {
                    p += 8;
                    char q = (*p == '"' || *p == '\'') ? *p++ : 0;
                    uint32_t parsed = 0;
                    if (parse_hex_color(p, &parsed)) {
                        bg = parsed;
                        has_bg = 1;
                    }
                    while (*p && *p != '>' && (q ? *p != q : (*p != ' ' && *p != '\t'))) p++;
                    if (q && *p == q) p++;
                } else {
                    p++;
                }
            }
            if (*p == '>') p++;

            if (!is_close && tag_len > 0) {
                html_tag_t t = HTML_TEXT;
                if (str_eq_ci(tag_start, "h1", tag_len)) t = HTML_H1;
                else if (str_eq_ci(tag_start, "p", tag_len)) t = HTML_P;
                else if (str_eq_ci(tag_start, "div", tag_len)) t = HTML_DIV;
                else if (str_eq_ci(tag_start, "button", tag_len)) t = HTML_BUTTON;
                else if (str_eq_ci(tag_start, "a", tag_len)) t = HTML_A;
                else if (str_eq_ci(tag_start, "br", tag_len)) t = HTML_BR;

                if (t != HTML_TEXT) {
                    html_box_t *b = &out->boxes[out->count++];
                    b->tag = t;
                    b->text[0] = '\0';
                    copy_bounded(b->href, sizeof(b->href), href_buf, 127);
                    if (t == HTML_H1) b->fg_color = 0xF8FAFC;
                    else if (t == HTML_A) b->fg_color = 0x38BDF8;
                    else if (t == HTML_BUTTON) b->fg_color = 0xF8FAFC;
                    else b->fg_color = 0xCBD5E1;
                    b->bg_color = bg;
                    b->has_bg = has_bg;
                    b->x = b->y = b->w = b->h = 0;
                }
            }
        } else {
            const char *ts = p;
            while (*p && *p != '<') p++;
            int len = (int)(p - ts);
            int only_ws = 1;
            for (int i = 0; i < len; i++) {
                if (ts[i] != ' ' && ts[i] != '\t' && ts[i] != '\n' && ts[i] != '\r') {
                    only_ws = 0;
                    break;
                }
            }
            if (!only_ws && len > 0) {
                html_box_t *b = &out->boxes[out->count++];
                b->tag = HTML_TEXT;
                copy_bounded(b->text, sizeof(b->text), ts, len);
                b->href[0] = '\0';
                b->fg_color = 0xE2E8F0;
                b->bg_color = 0;
                b->has_bg = 0;
                b->x = b->y = b->w = b->h = 0;
            }
        }
    }
}

void html_render(html_doc_t *doc, int view_x, int view_y, int view_w, int view_h) {
    if (!doc) return;

    uint32_t *fb = vbe_get_framebuffer();
    uint32_t pitch = vbe_get_pitch();
    int pad_x = 16;
    int clip_x1 = view_x;
    int clip_y1 = view_y;
    int clip_x2 = view_x + view_w;
    int clip_y2 = view_y + view_h;

    /* Clean dark panel background + subtle top accent rule */
    backbuf_fill_rect(view_x, view_y, view_w, view_h, 0x0F172A);
    backbuf_fill_rect(view_x, view_y, view_w, 3, 0x38BDF8);

    int pen_x = view_x + pad_x;
    int pen_y = view_y + 18;
    int line_h = 20;

    for (int i = 0; i < doc->count; i++) {
        html_box_t *b = &doc->boxes[i];
        int text_len = 0;
        while (b->text[text_len]) text_len++;

        int scale = (b->tag == HTML_H1) ? 2 : 1;
        line_h = (b->tag == HTML_H1) ? 30 : ((b->tag == HTML_BUTTON) ? 30 : 20);

        int text_w = (text_len > 0) ? vbe_measure_smooth_string(b->text, scale) : 0;
        int pad_inner = (b->tag == HTML_BUTTON) ? 20 : 12;
        int box_w = (text_len > 0) ? (text_w + pad_inner) : (view_w - pad_x * 2);

        if (b->tag == HTML_H1 || b->tag == HTML_P || b->tag == HTML_DIV || b->tag == HTML_BR) {
            if (pen_x != view_x + pad_x) {
                pen_x = view_x + pad_x;
                pen_y += line_h + 4;
            }
        }

        if (pen_x + box_w > clip_x2 - pad_x && pen_x != view_x + pad_x) {
            pen_x = view_x + pad_x;
            pen_y += line_h + 6;
        }

        b->x = pen_x;
        b->y = pen_y;
        b->w = box_w;
        b->h = line_h;

        if (b->has_bg) {
            backbuf_fill_rect(b->x, b->y, b->w, b->h, b->bg_color);
            draw_box_border(b->x, b->y, b->w, b->h, 0x334155);
        } else if (b->tag == HTML_BUTTON) {
            backbuf_fill_rect(b->x, b->y, b->w, b->h, 0x1E293B);
            draw_box_border(b->x, b->y, b->w, b->h, 0x475569);
            backbuf_fill_rect(b->x, b->y + b->h - 2, b->w, 2, 0x38BDF8);
        }

        if (text_len > 0 && fb) {
            int tx = b->x + (b->tag == HTML_BUTTON ? 10 : 4);
            int ty = b->y + (b->tag == HTML_BUTTON ? 7 : 4);
            int drawn_w = vbe_draw_smooth_string(
                tx, ty, b->text, scale, b->fg_color, fb, pitch,
                clip_x1, clip_y1, clip_x2, clip_y2
            );
            if (b->tag == HTML_A || b->href[0] != '\0') {
                backbuf_fill_rect(tx, ty + (10 * scale) + 2, drawn_w, 2, 0x38BDF8);
            }
        }

        if (b->tag == HTML_H1 || b->tag == HTML_P || b->tag == HTML_BR) {
            pen_x = view_x + pad_x;
            pen_y += line_h + (b->tag == HTML_H1 ? 10 : 6);
        } else {
            pen_x += box_w + 10;
        }

        if (pen_y > clip_y2) break;
    }

    vbe_mark_dirty(view_x, view_y, view_w, view_h);
}

const html_box_t *html_hit_test(const html_doc_t *doc, int mouse_x, int mouse_y) {
    if (!doc) return 0;
    for (int i = doc->count - 1; i >= 0; i--) {
        const html_box_t *b = &doc->boxes[i];
        if (mouse_x >= b->x && mouse_x < b->x + b->w &&
            mouse_y >= b->y && mouse_y < b->y + b->h) {
            if (b->tag == HTML_A || b->tag == HTML_BUTTON || b->href[0] != '\0') {
                return b;
            }
        }
    }
    return 0;
}
