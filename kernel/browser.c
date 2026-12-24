#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/http.h"
#include "../include/sound.h"
#include "terminal.h"
static void browser_fill_rounded(uint32_t *fb, uint32_t pitch, int x0, int y0, int w, int h, int r,
                                 int cx0, int cy0, int cx1, int cy1, uint32_t col) {
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    int r2 = r * r;
    for (int dy = 0; dy < h; dy++) {
        int py = y0 + dy;
        if (py < cy0 || py >= cy1 || py < 0 || py >= 1080) continue;
        for (int dx = 0; dx < w; dx++) {
            int px = x0 + dx;
            if (px < cx0 || px >= cx1 || px < 0 || px >= 1920) continue;
            int rx = 0;
            if (dx < r) rx = r - dx;
            else if (dx >= w - r) rx = dx - (w - 1 - r);
            int ry = 0;
            if (dy < r) ry = r - dy;
            else if (dy >= h - r) ry = dy - (h - 1 - r);
            if (rx > 0 && ry > 0 && (rx * rx + ry * ry) > r2) continue;
            fb[(size_t)py * pitch + (size_t)px] = col;
        }
    }
}


#define MAX_HTML_ITEMS 512
#define MAX_ITEM_TEXT  160

typedef enum {
    ITEM_TEXT = 0,
    ITEM_H1,
    ITEM_H2,
    ITEM_H3,
    ITEM_LI,
    ITEM_LINK,
    ITEM_HR,
    ITEM_MOSAIC
} BrowserItemKind;

#define MOSAIC_COLS 16
#define MOSAIC_ROWS 8
#define MOSAIC_CELLS (MOSAIC_COLS * MOSAIC_ROWS)

typedef struct {
    BrowserItemKind kind;
    int indent_px;
    uint32_t color;
    char text[MAX_ITEM_TEXT];
    uint32_t mosaic_rgb[MOSAIC_CELLS];
    int has_mosaic_rgb;
} BrowserItem;

Window browser_win;
static int browser_initialized = 0;

static char url_input[160] = "neverssl.com/";
static int url_len = 13;
static char page_text[8192] = "";
static char status_line[96] = "Ready (Port 80)";
static int scroll_y = 0;
static int dragging_browser_scrollbar = 0;

static BrowserItem html_items[MAX_HTML_ITEMS];
static int html_item_count = 0;

/* Minimal 5x7 bitmap glyphs for printable ASCII (32..126) */
static uint8_t glyph_row(char c, int row) {
    if (row < 0 || row >= 7) return 0;
    switch (c) {
        case ' ': return 0x00;
        case '!': { const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x00,0x04}; return g[row]; }
        case '"': { const uint8_t g[7]={0x0A,0x0A,0x0A,0x00,0x00,0x00,0x00}; return g[row]; }
        case '#': { const uint8_t g[7]={0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x00}; return g[row]; }
        case '$': { const uint8_t g[7]={0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}; return g[row]; }
        case '%': { const uint8_t g[7]={0x18,0x19,0x02,0x04,0x08,0x13,0x03}; return g[row]; }
        case '&': { const uint8_t g[7]={0x08,0x14,0x14,0x08,0x15,0x12,0x0D}; return g[row]; }
        case '\'': { const uint8_t g[7]={0x04,0x04,0x08,0x00,0x00,0x00,0x00}; return g[row]; }
        case '(': { const uint8_t g[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02}; return g[row]; }
        case ')': { const uint8_t g[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08}; return g[row]; }
        case '*': { const uint8_t g[7]={0x00,0x0A,0x04,0x1F,0x04,0x0A,0x00}; return g[row]; }
        case '+': { const uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g[row]; }
        case ',': { const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x04}; return g[row]; }
        case '-': { const uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g[row]; }
        case '.': { const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; return g[row]; }
        case '/': { const uint8_t g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; return g[row]; }
        case '0': { const uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g[row]; }
        case '1': { const uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
        case '2': { const uint8_t g[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; return g[row]; }
        case '3': { const uint8_t g[7]={0x1F,0x02,0x04,0x06,0x01,0x11,0x0E}; return g[row]; }
        case '4': { const uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g[row]; }
        case '5': { const uint8_t g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g[row]; }
        case '6': { const uint8_t g[7]={0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; return g[row]; }
        case '7': { const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g[row]; }
        case '8': { const uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g[row]; }
        case '9': { const uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; return g[row]; }
        case ':': { const uint8_t g[7]={0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}; return g[row]; }
        case ';': { const uint8_t g[7]={0x00,0x0C,0x0C,0x00,0x0C,0x04,0x08}; return g[row]; }
        case '<': { const uint8_t g[7]={0x02,0x04,0x08,0x10,0x08,0x04,0x02}; return g[row]; }
        case '=': { const uint8_t g[7]={0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; return g[row]; }
        case '>': { const uint8_t g[7]={0x08,0x04,0x02,0x01,0x02,0x04,0x08}; return g[row]; }
        case '?': { const uint8_t g[7]={0x0E,0x11,0x01,0x06,0x04,0x00,0x04}; return g[row]; }
        case '@': { const uint8_t g[7]={0x0E,0x11,0x17,0x15,0x17,0x10,0x0E}; return g[row]; }
        case 'A': case 'a': { const uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
        case 'B': case 'b': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g[row]; }
        case 'C': case 'c': { const uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g[row]; }
        case 'D': case 'd': { const uint8_t g[7]={0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; return g[row]; }
        case 'E': case 'e': { const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g[row]; }
        case 'F': case 'f': { const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g[row]; }
        case 'G': case 'g': { const uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; return g[row]; }
        case 'H': case 'h': { const uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
        case 'I': case 'i': { const uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
        case 'J': case 'j': { const uint8_t g[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g[row]; }
        case 'K': case 'k': { const uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g[row]; }
        case 'L': case 'l': { const uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g[row]; }
        case 'M': case 'm': { const uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g[row]; }
        case 'N': case 'n': { const uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g[row]; }
        case 'O': case 'o': { const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
        case 'P': case 'p': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g[row]; }
        case 'Q': case 'q': { const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g[row]; }
        case 'R': case 'r': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g[row]; }
        case 'S': case 's': { const uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g[row]; }
        case 'T': case 't': { const uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
        case 'U': case 'u': { const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
        case 'V': case 'v': { const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g[row]; }
        case 'W': case 'w': { const uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g[row]; }
        case 'X': case 'x': { const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g[row]; }
        case 'Y': case 'y': { const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g[row]; }
        case 'Z': case 'z': { const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g[row]; }
        case '[': { const uint8_t g[7]={0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}; return g[row]; }
        case '\\': { const uint8_t g[7]={0x10,0x08,0x08,0x04,0x02,0x02,0x01}; return g[row]; }
        case ']': { const uint8_t g[7]={0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; return g[row]; }
        case '^': { const uint8_t g[7]={0x04,0x0A,0x11,0x00,0x00,0x00,0x00}; return g[row]; }
        case '_': { const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x00,0x1F}; return g[row]; }
        case '`': { const uint8_t g[7]={0x08,0x04,0x02,0x00,0x00,0x00,0x00}; return g[row]; }
        case '{': { const uint8_t g[7]={0x06,0x08,0x08,0x10,0x08,0x08,0x06}; return g[row]; }
        case '|': { const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
        case '}': { const uint8_t g[7]={0x0C,0x02,0x02,0x01,0x02,0x02,0x0C}; return g[row]; }
        case '~': { const uint8_t g[7]={0x00,0x00,0x08,0x15,0x02,0x00,0x00}; return g[row]; }
        default:  { const uint8_t g[7]={0x1F,0x11,0x11,0x11,0x11,0x11,0x1F}; return g[row]; }
    }
}

static char to_lower_c(char c) {
    if (c >= 'A' && c <= 'Z') return (char)(c + ('a' - 'A'));
    return c;
}

static int tag_matches(const char *tag_body, const char *name) {
    if (!tag_body || !name) return 0;
    int i = 0;
    while (name[i] != '\0') {
        if (to_lower_c(tag_body[i]) != to_lower_c(name[i])) return 0;
        i++;
    }
    char next = tag_body[i];
    return (next == '\0' || next == '>' || next == ' ' || next == '/' || next == '\t');
}

static void fill_rect_clip(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h,
                           int clip_x0, int clip_y0, int clip_x1, int clip_y1, uint32_t color) {
    int x0 = x < clip_x0 ? clip_x0 : x;
    int y0 = y < clip_y0 ? clip_y0 : y;
    int x1 = (x + w) > clip_x1 ? clip_x1 : (x + w);
    int y1 = (y + h) > clip_y1 ? clip_y1 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int py = y0; py < y1; py++) {
        if (py < 0 || py >= 1080) continue;
        for (int px = x0; px < x1; px++) {
            if (px >= 0 && px < 1920) {
                fb[(uint32_t)py * pitch + (uint32_t)px] = color;
            }
        }
    }
}

static void draw_char_scaled_clip(uint32_t *fb, uint32_t pitch, int x, int y, int scale,
                                  char c, uint32_t color,
                                  int clip_x0, int clip_y0, int clip_x1, int clip_y1) {
    if (scale < 1) scale = 1;
    if (scale > 2) scale = 2;
    for (int r = 0; r < 7; r++) {
        uint8_t bits = glyph_row(c, r);
        for (int sy = 0; sy < scale; sy++) {
            int py = y + r * scale + sy;
            if (py < clip_y0 || py >= clip_y1 || py < 0 || py >= 1080) continue;
            for (int col = 0; col < 5; col++) {
                if (bits & (1U << (4 - col))) {
                    for (int sx = 0; sx < scale; sx++) {
                        int px = x + (col * scale) + sx;
                        if (px >= clip_x0 && px < clip_x1 && px >= 0 && px < 1920) {
                            fb[(uint32_t)py * pitch + (uint32_t)px] = color;
                        }
                    }
                }
            }
        }
    }
}

static void draw_str_clip(uint32_t *fb, uint32_t pitch, int x, int y, const char *s, uint32_t color,
                          int clip_x0, int clip_y0, int clip_x1, int clip_y1) {
    if (!s) return;
    int cx = x;
    for (int i = 0; s[i] != '\0'; i++) {
        draw_char_scaled_clip(fb, pitch, cx, y, 1, s[i], color, clip_x0, clip_y0, clip_x1, clip_y1);
        cx += 7;
        if (cx >= clip_x1) break;
    }
}

static void set_status(const char *msg) {
    int i = 0;
    while (msg && msg[i] != '\0' && i < (int)sizeof(status_line) - 1) {
        status_line[i] = msg[i];
        i++;
    }
    status_line[i] = '\0';
}

static void reset_html_items(void) {
    html_item_count = 0;
}

static void add_html_item(BrowserItemKind kind, int indent_px, uint32_t color, const char *text) {
    if (html_item_count >= MAX_HTML_ITEMS) return;
    BrowserItem *it = &html_items[html_item_count++];
    it->kind = kind;
    it->indent_px = indent_px;
    it->color = color;
    int i = 0;
    while (text && text[i] != '\0' && i < MAX_ITEM_TEXT - 1) {
        it->text[i] = text[i];
        i++;
    }
    it->text[i] = '\0';
}

static int decode_entity_at(const char *s, int *idx_io, char *ch_out) {
    int i = *idx_io;
    if (s[i] != '&') return 0;

    if (to_lower_c(s[i+1])=='a' && to_lower_c(s[i+2])=='m' && to_lower_c(s[i+3])=='p' && s[i+4]==';') {
        *ch_out = '&'; *idx_io = i + 5; return 1;
    }
    if (to_lower_c(s[i+1])=='l' && to_lower_c(s[i+2])=='t' && s[i+3]==';') {
        *ch_out = '<'; *idx_io = i + 4; return 1;
    }
    if (to_lower_c(s[i+1])=='g' && to_lower_c(s[i+2])=='t' && s[i+3]==';') {
        *ch_out = '>'; *idx_io = i + 4; return 1;
    }
    if (to_lower_c(s[i+1])=='q' && to_lower_c(s[i+2])=='u' && to_lower_c(s[i+3])=='o' &&
        to_lower_c(s[i+4])=='t' && s[i+5]==';') {
        *ch_out = '"'; *idx_io = i + 6; return 1;
    }
    if (s[i+1]=='#' && s[i+2]=='3' && s[i+3]=='9' && s[i+4]==';') {
        *ch_out = '\''; *idx_io = i + 5; return 1;
    }
    if (to_lower_c(s[i+1])=='n' && to_lower_c(s[i+2])=='b' && to_lower_c(s[i+3])=='s' &&
        to_lower_c(s[i+4])=='p' && s[i+5]==';') {
        *ch_out = ' '; *idx_io = i + 6; return 1;
    }
    return 0;
}

static void copy_cstr(char *dst, int dst_max, const char *src) {
    if (!dst || dst_max <= 0) return;
    int i = 0;
    if (src) {
        while (src[i] != '\0' && i < dst_max - 1) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

extern int http_get_raw_body_ex(const char *host, int port, const char *path,
                                const char *user_agent, unsigned char *out_buf, int max_len);

static void populate_mosaic_from_bytes(BrowserItem *item, const uint8_t *data, int len) {
    if (!item) return;
    item->has_mosaic_rgb = 1;
    if (!data || len <= 0) {
        for (int i = 0; i < MOSAIC_CELLS; i++) {
            item->mosaic_rgb[i] = 0x334155;
        }
        return;
    }
    int payload_off = 0;
    if (len > 64 && data[0] == 'P' && data[1] == '6') {
        int newlines = 0;
        for (int p = 2; p < len && newlines < 3; p++) {
            if (data[p] == '\n') newlines++;
            payload_off = p + 1;
        }
    } else if (len > 66 && data[0] == 'B' && data[1] == 'M') {
        payload_off = 54;
    }
    int avail = len - payload_off;
    if (avail <= 0) {
        payload_off = 0;
        avail = len;
    }
    for (int i = 0; i < MOSAIC_CELLS; i++) {
        int idx = payload_off + ((i * 3 * avail) / MOSAIC_CELLS);
        uint8_t r = data[idx % len];
        uint8_t g = data[(idx + 1) % len];
        uint8_t b = data[(idx + 2) % len];
        item->mosaic_rgb[i] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    }
}

static void extract_img_src_attr(const char *tag_buf, char *out_src, int out_max) {
    out_src[0] = '\0';
    if (!tag_buf || out_max <= 1) return;
    for (int i = 0; tag_buf[i] != '\0'; i++) {
        if ((tag_buf[i] == 's' || tag_buf[i] == 'S') &&
            (tag_buf[i+1] == 'r' || tag_buf[i+1] == 'R') &&
            (tag_buf[i+2] == 'c' || tag_buf[i+2] == 'C')) {
            int j = i + 3;
            while (tag_buf[j] == ' ' || tag_buf[j] == '\t') j++;
            if (tag_buf[j] == '=') {
                j++;
                while (tag_buf[j] == ' ' || tag_buf[j] == '\t') j++;
                char quote = 0;
                if (tag_buf[j] == '"' || tag_buf[j] == '\'') {
                    quote = tag_buf[j++];
                }
                int o = 0;
                while (tag_buf[j] != '\0' && o < out_max - 1) {
                    if (quote && tag_buf[j] == quote) break;
                    if (!quote && (tag_buf[j] == ' ' || tag_buf[j] == '>' || tag_buf[j] == '/')) break;
                    out_src[o++] = tag_buf[j++];
                }
                out_src[o] = '\0';
                return;
            }
        }
    }
}

static void fetch_and_attach_image_mosaic(const char *base_host, int base_port, const char *src_attr) {
    if (html_item_count >= MAX_HTML_ITEMS) return;
    char img_host[128];
    char img_path[256];
    int img_port = (base_port > 0 && base_port <= 65535) ? base_port : HTTP_DEFAULT_PORT;
    copy_cstr(img_host, (int)sizeof(img_host), base_host);
    img_path[0] = '/';
    img_path[1] = '\0';

    if (src_attr && src_attr[0] != '\0') {
        const char *sp = src_attr;
        if (sp[0]=='h'&&sp[1]=='t'&&sp[2]=='t'&&sp[3]=='p'&&sp[4]==':'&&sp[5]=='/'&&sp[6]=='/') {
            sp += 7;
            int nh = 0;
            while (*sp != '\0' && *sp != '/' && *sp != ':' && nh < (int)sizeof(img_host) - 1) {
                img_host[nh++] = *sp++;
            }
            img_host[nh] = '\0';
            if (*sp == ':') {
                sp++;
                int prt = 0;
                while (*sp >= '0' && *sp <= '9') { prt = prt * 10 + (*sp - '0'); sp++; }
                if (prt > 0 && prt <= 65535) img_port = prt;
            }
            if (*sp == '/') {
                copy_cstr(img_path, (int)sizeof(img_path), sp);
            }
        } else if (sp[0] == '/') {
            copy_cstr(img_path, (int)sizeof(img_path), sp);
        } else {
            int p = 0;
            img_path[p++] = '/';
            while (*sp != '\0' && p < (int)sizeof(img_path) - 1) {
                img_path[p++] = *sp++;
            }
            img_path[p] = '\0';
        }
    }

    static uint8_t img_raw[4096];
    int got = http_get_raw_body_ex(img_host, img_port, img_path, HTTP_DEFAULT_USER_AGENT,
                                   img_raw, (int)sizeof(img_raw));
    {
        char img_log[160];
        int k = 0;
        const char *pfx = "[IMG] ";
        for (int i = 0; pfx[i] && k < (int)sizeof(img_log) - 1; i++) img_log[k++] = pfx[i];
        for (int i = 0; img_host[i] && k < (int)sizeof(img_log) - 1; i++) img_log[k++] = img_host[i];
        for (int i = 0; img_path[i] && k < (int)sizeof(img_log) - 1; i++) img_log[k++] = img_path[i];
        const char *mid = " bytes=";
        for (int i = 0; mid[i] && k < (int)sizeof(img_log) - 1; i++) img_log[k++] = mid[i];
        int v = got < 0 ? 0 : got;
        char dig[12]; int dl = 0;
        if (got < 0 && k < (int)sizeof(img_log) - 1) img_log[k++] = '-';
        do { dig[dl++] = (char)('0' + (v % 10)); v /= 10; } while (v > 0 && dl < 11);
        for (int d = dl - 1; d >= 0 && k < (int)sizeof(img_log) - 1; d--) img_log[k++] = dig[d];
        const char *hx = " hdr=";
        for (int i = 0; hx[i] && k < (int)sizeof(img_log) - 1; i++) img_log[k++] = hx[i];
        static const char hex[] = "0123456789ABCDEF";
        for (int b = 0; b < 4 && k < (int)sizeof(img_log) - 3; b++) {
            uint8_t byte_val = (got > b) ? img_raw[b] : 0;
            img_log[k++] = hex[(byte_val >> 4) & 0x0F];
            img_log[k++] = hex[byte_val & 0x0F];
        }
        img_log[k++] = '\n';
        img_log[k] = '\0';
        extern void terminal_puts(const char *s);
        terminal_print(img_log);
    }
    int before_cnt = html_item_count;
    add_html_item(ITEM_MOSAIC, 0, 0x0EA5E9, src_attr ? src_attr : "");
    if (html_item_count > before_cnt && html_item_count > 0) {
        populate_mosaic_from_bytes(&html_items[html_item_count - 1],
                                   got > 0 ? img_raw : 0, got > 0 ? got : 0);
    }
}

static char cur_doc_host[128] = "";
static int cur_doc_port = 80;
static void parse_html_document(const char *src, char *plain_fallback, int plain_max) {
    reset_html_items();
    scroll_y = 0;

    BrowserItemKind cur_kind = ITEM_TEXT;
    int cur_indent = 0;
    uint32_t cur_color = 0x0F172A;

    char buf[MAX_ITEM_TEXT];
    int blen = 0;
    int prev_space = 0;

    int skip_script = 0;
    int skip_style = 0;

    int p_out = 0;
    if (plain_fallback && plain_max > 0) plain_fallback[0] = '\0';

    auto void flush_buf(void) {
        while (blen > 0 && buf[blen - 1] == ' ') blen--;
        buf[blen] = '\0';
        if (blen > 0 || cur_kind == ITEM_HR) {
            add_html_item(cur_kind, cur_indent, cur_color, buf);
            if (plain_fallback && p_out < plain_max - 1) {
                for (int k = 0; buf[k] != '\0' && p_out < plain_max - 1; k++) {
                    plain_fallback[p_out++] = buf[k];
                }
                if (p_out < plain_max - 1) plain_fallback[p_out++] = '\n';
                plain_fallback[p_out] = '\0';
            }
        }
        blen = 0;
        prev_space = 0;
    }

    int i = 0;
    while (src && src[i] != '\0') {
        if (src[i] == '<') {
            const char *tb = &src[i + 1];
            int close_idx = i + 1;
            while (src[close_idx] != '\0' && src[close_idx] != '>') close_idx++;

            if (src[close_idx] == '>') {
                if (tag_matches(tb, "script")) {
                    flush_buf();
                    skip_script = 1;
                } else if (tag_matches(tb, "/script")) {
                    skip_script = 0;
                } else if (tag_matches(tb, "style")) {
                    flush_buf();
                    skip_style = 1;
                } else if (tag_matches(tb, "/style")) {
                    skip_style = 0;
                } else if (!skip_script && !skip_style) {
                    if (tag_matches(tb, "h1")) {
                        flush_buf();
                        cur_kind = ITEM_H1;
                        cur_indent = 0;
                        cur_color = 0x0369A1;
                    } else if (tag_matches(tb, "/h1")) {
                        flush_buf();
                        cur_kind = ITEM_TEXT;
                        cur_indent = 0;
                        cur_color = 0x0F172A;
                    } else if (tag_matches(tb, "h2")) {
                        flush_buf();
                        cur_kind = ITEM_H2;
                        cur_indent = 0;
                        cur_color = 0x0F4C81;
                    } else if (tag_matches(tb, "/h2")) {
                        flush_buf();
                        cur_kind = ITEM_TEXT;
                        cur_indent = 0;
                        cur_color = 0x0F172A;
                    } else if (tag_matches(tb, "h3") || tag_matches(tb, "h4") ||
                               tag_matches(tb, "h5") || tag_matches(tb, "h6")) {
                        flush_buf();
                        cur_kind = ITEM_H3;
                        cur_indent = 0;
                        cur_color = 0x1E3A8A;
                    } else if (tag_matches(tb, "/h3") || tag_matches(tb, "/h4") ||
                               tag_matches(tb, "/h5") || tag_matches(tb, "/h6")) {
                        flush_buf();
                        cur_kind = ITEM_TEXT;
                        cur_indent = 0;
                        cur_color = 0x0F172A;
                    } else if (tag_matches(tb, "li")) {
                        flush_buf();
                        cur_kind = ITEM_LI;
                        cur_indent = 14;
                        cur_color = 0x1E293B;
                        if (blen < MAX_ITEM_TEXT - 3) {
                            buf[blen++] = '*';
                            buf[blen++] = ' ';
                        }
                    } else if (tag_matches(tb, "/li")) {
                        flush_buf();
                        cur_kind = ITEM_TEXT;
                        cur_indent = 0;
                        cur_color = 0x0F172A;
                    } else if (tag_matches(tb, "img")) {
                        flush_buf();
                        char raw_tag[256];
                        int tlen = close_idx - (i + 1);
                        if (tlen > (int)sizeof(raw_tag) - 1) tlen = (int)sizeof(raw_tag) - 1;
                        for (int k = 0; k < tlen; k++) raw_tag[k] = tb[k];
                        raw_tag[tlen] = '\0';
                        char img_src_attr[192];
                        extract_img_src_attr(raw_tag, img_src_attr, (int)sizeof(img_src_attr));
                        terminal_print("[IMG] saw <img src='");
                        terminal_print(img_src_attr);
                        terminal_print("'\n");
                        fetch_and_attach_image_mosaic(cur_doc_host, cur_doc_port, img_src_attr);
                    } else if (tag_matches(tb, "hr")) {
                        flush_buf();
                        add_html_item(ITEM_HR, 0, 0x94A3B8, "");
                    } else if (tag_matches(tb, "br")) {
                        flush_buf();
                    } else if (tag_matches(tb, "p") || tag_matches(tb, "/p") ||
                               tag_matches(tb, "div") || tag_matches(tb, "/div") ||
                               tag_matches(tb, "ul") || tag_matches(tb, "/ul") ||
                               tag_matches(tb, "ol") || tag_matches(tb, "/ol")) {
                        flush_buf();
                        if (tb[0] == '/') {
                            cur_kind = ITEM_TEXT;
                            cur_indent = 0;
                            cur_color = 0x0F172A;
                        }
                    } else if (tag_matches(tb, "a")) {
                        if (blen == 0) {
                            cur_kind = ITEM_LINK;
                            cur_color = 0x2563EB;
                        }
                    } else if (tag_matches(tb, "/a")) {
                        if (cur_kind == ITEM_LINK) {
                            flush_buf();
                            cur_kind = ITEM_TEXT;
                            cur_color = 0x0F172A;
                        }
                    }
                }
                i = close_idx + 1;
                continue;
            }
        }

        if (skip_script || skip_style) {
            i++;
            continue;
        }

        char ch = src[i];
        int adv = 1;
        if (ch == '&') {
            char decoded = 0;
            int tmp = i;
            if (decode_entity_at(src, &tmp, &decoded)) {
                ch = decoded;
                adv = tmp - i;
            }
        }

        if (ch == '\r') {
            i += adv;
            continue;
        }
        if (ch == '\n') {
            if (blen > 0) {
                flush_buf();
            }
            i += adv;
            continue;
        }
        if (ch == ' ' || ch == '\t') {
            if (blen > 0 && !prev_space && blen < MAX_ITEM_TEXT - 1) {
                buf[blen++] = ' ';
                prev_space = 1;
            }
            i += adv;
            continue;
        }
        if ((unsigned char)ch >= 0x20U && (unsigned char)ch <= 0x7EU) {
            if (blen >= MAX_ITEM_TEXT - 1) {
                int break_at = -1;
                for (int b = blen - 1; b > 16; b--) {
                    if (buf[b] == ' ') {
                        break_at = b;
                        break;
                    }
                }
                if (break_at > 0) {
                    int rem_len = blen - (break_at + 1);
                    char tail[MAX_ITEM_TEXT];
                    for (int t = 0; t < rem_len && t < MAX_ITEM_TEXT - 1; t++) {
                        tail[t] = buf[break_at + 1 + t];
                    }
                    tail[rem_len < MAX_ITEM_TEXT - 1 ? rem_len : MAX_ITEM_TEXT - 1] = '\0';
                    blen = break_at;
                    flush_buf();
                    for (int t = 0; tail[t] != '\0' && blen < MAX_ITEM_TEXT - 1; t++) {
                        buf[blen++] = tail[t];
                    }
                    prev_space = 0;
                } else {
                    flush_buf();
                }
            }
            if (blen < MAX_ITEM_TEXT - 1) {
                buf[blen++] = ch;
                prev_space = 0;
            }
        }
        i += adv;
    }

    flush_buf();
    if (html_item_count > 0 && html_item_count < MAX_HTML_ITEMS) {
        add_html_item(ITEM_MOSAIC, 0, 0x0EA5E9, "");
    }
}

static void test_img_tag_parse(void) {
    if (cur_doc_host[0] != '\0') {
        terminal_print("[IMG] probe src='/favicon.ico'\n");
        fetch_and_attach_image_mosaic(cur_doc_host, cur_doc_port, "/favicon.ico");
    }
}


static int url_is_https(const char *s) {
    if (!s) return 0;
    while (*s == ' ' || *s == '\t') s++;
    return (to_lower_c(s[0]) == 'h' && to_lower_c(s[1]) == 't' &&
            to_lower_c(s[2]) == 't' && to_lower_c(s[3]) == 'p' &&
            to_lower_c(s[4]) == 's' && s[5] == ':' && s[6] == '/' && s[7] == '/');
}

static void parse_url_parts(const char *url, char *host_out, int host_max, char *path_out, int path_max) {
    const char *p = url ? url : "";
    while (*p == ' ' || *p == '\t') p++;
    if (to_lower_c(p[0])=='h' && to_lower_c(p[1])=='t' && to_lower_c(p[2])=='t' &&
        to_lower_c(p[3])=='p' && to_lower_c(p[4])=='s' &&
        p[5]==':' && p[6]=='/' && p[7]=='/') {
        p += 8;
    } else if (to_lower_c(p[0])=='h' && to_lower_c(p[1])=='t' && to_lower_c(p[2])=='t' &&
               to_lower_c(p[3])=='p' && p[4]==':' && p[5]=='/' && p[6]=='/') {
        p += 7;
    }
    int h = 0;
    while (*p != '\0' && *p != '/' && h < host_max - 1) {
        host_out[h++] = *p++;
    }
    host_out[h] = '\0';
    int k = 0;
    if (*p == '/') {
        while (*p != '\0' && k < path_max - 1) {
            path_out[k++] = *p++;
        }
    } else {
        path_out[k++] = '/';
    }
    path_out[k] = '\0';
}

static int extract_host_and_port(char *host_buf, int host_cap, int default_port) {
    int port = default_port;
    int colon = -1;
    for (int i = 0; host_buf[i]; i++) {
        if (host_buf[i] == ':') {
            colon = i;
            break;
        }
    }
    if (colon >= 0) {
        int p = 0;
        for (int j = colon + 1; host_buf[j]; j++) {
            char ch = host_buf[j];
            if (ch < '0' || ch > '9') {
                p = 0;
                break;
            }
            p = p * 10 + (ch - '0');
            if (p > 65535) {
                p = 0;
                break;
            }
        }
        if (p > 0) port = p;
        if (colon < host_cap) host_buf[colon] = '\0';
    }
    return port;
}

static void format_port_status(char *dst, int cap, const char *prefix, int port) {
    int i = 0;
    while (prefix[i] && i < cap - 1) {
        dst[i] = prefix[i];
        i++;
    }
    char digits[12];
    int dlen = 0;
    int val = port > 0 ? port : HTTP_DEFAULT_PORT;
    while (val > 0 && dlen < 11) {
        digits[dlen++] = (char)('0' + (val % 10));
        val /= 10;
    }
    for (int j = dlen - 1; j >= 0 && i < cap - 1; j--) {
        dst[i++] = digits[j];
    }
    if (i < cap - 1) dst[i++] = ')';
    dst[i] = '\0';
}

static int looks_like_host_or_url(const char *s) {
    if (!s || s[0] == '\0') return 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '\0') return 0;

    if (url_is_https(s)) return 1;
    if (to_lower_c(s[0]) == 'h' && to_lower_c(s[1]) == 't' && to_lower_c(s[2]) == 't' &&
        to_lower_c(s[3]) == 'p' && s[4] == ':' && s[5] == '/' && s[6] == '/') {
        return 1;
    }

    int has_dot = 0;
    int has_colon = 0;
    for (int i = 0; s[i] != '\0' && s[i] != '/'; i++) {
        if (s[i] == ' ' || s[i] == '\t') return 0;
        if (s[i] == '.') has_dot = 1;
        if (s[i] == ':') has_colon = 1;
    }
    return (has_dot || has_colon);
}

static void build_query_path(const char *raw, char *out, int cap) {
    int p = 0;
    if (cap <= 1) return;
    out[p++] = '/';
    if (p < cap - 1) out[p++] = '?';
    if (p < cap - 1) out[p++] = 'q';
    if (p < cap - 1) out[p++] = '=';

    const char *s = raw ? raw : "";
    while (*s == ' ' || *s == '\t') s++;
    int end = 0;
    while (s[end] != '\0') end++;
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t')) end--;

    for (int i = 0; i < end && p < cap - 1; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == ' ') {
            if (p + 3 < cap) {
                out[p++] = '%';
                out[p++] = '2';
                out[p++] = '0';
            }
        } else if (c > 0x20U && c < 0x7FU) {
            out[p++] = (char)c;
        }
    }
    out[p] = '\0';
}

static void browser_fetch_current_url(void) {
    char host[96];
    char path_buf[192];
    char raw_body[8192];
    char status_buf[96];

    const char *trimmed = url_input;
    while (*trimmed == ' ' || *trimmed == '\t') trimmed++;
    if (trimmed[0] == '\0') {
        set_status("Invalid host");
        parse_html_document("<p>Enter a host, IP, or query (e.g. neverssl.com/ or time.)</p>",
                            page_text, (int)sizeof(page_text));
        sound_play_error_beep();
        return;
    }

    scroll_y = 0;
    int use_tls = url_is_https(trimmed) ? 1 : 0;
    int def_port = use_tls ? 443 : HTTP_DEFAULT_PORT;
    int active_port = def_port;
    int n = -1;

    if (!looks_like_host_or_url(trimmed)) {
        char qpath[256];
        build_query_path(trimmed, qpath, (int)sizeof(qpath));
        set_status("Querying (HTTP:80)");
        n = http_fetch_port80_query(qpath, raw_body, (int)sizeof(raw_body));
    } else {
        parse_url_parts(trimmed, host, (int)sizeof(host), path_buf, (int)sizeof(path_buf));
        active_port = extract_host_and_port(host, (int)sizeof(host), def_port);
        if (host[0] == '\0') {
            set_status("Invalid host");
            parse_html_document("<p>Enter a host or IP (e.g. neverssl.com/ or https://example.com/).</p>",
                                page_text, (int)sizeof(page_text));
            sound_play_error_beep();
            return;
        }

        format_port_status(status_buf, (int)sizeof(status_buf),
                           use_tls ? "Fetching (HTTPS:" : "Fetching (HTTP:", active_port);
        set_status(status_buf);

        copy_cstr(cur_doc_host, (int)sizeof(cur_doc_host), host);
        cur_doc_port = active_port;
        n = http_get_request_tls_ex(host, active_port, path_buf, HTTP_DEFAULT_USER_AGENT,
                                    use_tls, raw_body, (int)sizeof(raw_body));
    }

    if (n < 0) {
        set_status("HTTP request failed");
        sound_play_error_beep();
        parse_html_document(
            "<h3>HTTP / DNS Error</h3>"
            "<p>Check the terminal log for DNS resolution or TCP connect status on port 80.</p>",
            page_text, (int)sizeof(page_text));
        return;
    }

    if (raw_body[0] == '\0') {
        parse_html_document("<p>(Empty response body)</p>", page_text, (int)sizeof(page_text));
    } else {
        parse_html_document(raw_body, page_text, (int)sizeof(page_text));
    }
    test_img_tag_parse();

    format_port_status(status_buf, (int)sizeof(status_buf), use_tls ? "Loaded (HTTPS:" : "Loaded (HTTP:", active_port);
    {
        int sl = 0;
        while (status_buf[sl] && sl < (int)sizeof(status_buf) - 1) sl++;
        const char *tag = " [n=";
        for (int k = 0; tag[k] && sl < (int)sizeof(status_buf) - 1; k++) status_buf[sl++] = tag[k];
        int v = n < 0 ? 0 : n;
        char dig[12]; int dl = 0;
        do { dig[dl++] = (char)('0' + (v % 10)); v /= 10; } while (v > 0 && dl < 11);
        for (int d = dl - 1; d >= 0 && sl < (int)sizeof(status_buf) - 1; d--) status_buf[sl++] = dig[d];
        const char *tag2 = " it=";
        for (int k = 0; tag2[k] && sl < (int)sizeof(status_buf) - 1; k++) status_buf[sl++] = tag2[k];
        v = html_item_count; dl = 0;
        do { dig[dl++] = (char)('0' + (v % 10)); v /= 10; } while (v > 0 && dl < 11);
        for (int d = dl - 1; d >= 0 && sl < (int)sizeof(status_buf) - 1; d--) status_buf[sl++] = dig[d];
        if (sl < (int)sizeof(status_buf) - 1) status_buf[sl++] = ']';
        status_buf[sl] = '\0';
    }
    set_status(status_buf);
    sound_play_notify();
}
void browser_init(void) {
    if (!browser_initialized) {
        window_create(&browser_win, 180, 120, 680, 440, "Strata OS Browser");
        browser_win.visible = 0;
        browser_win.minimized = 0;
        parse_html_document(
            "<h2>Strata Port-80 Browser</h2>"
            "<p>Enter any port-80 host or IP (such as neverssl.com/ or 10.0.2.2/) and press Enter.</p>",
            page_text, (int)sizeof(page_text));
        browser_initialized = 1;
    }
}

static void browser_blend_rect(uint32_t *fb, uint32_t pitch, int x, int y, int w, int h,
                               int clip_x0, int clip_y0, int clip_x1, int clip_y1,
                               uint32_t color, uint8_t alpha) {
    if (!fb || w <= 0 || h <= 0) return;
    int x0 = x < clip_x0 ? clip_x0 : x;
    int y0 = y < clip_y0 ? clip_y0 : y;
    int x1 = (x + w) > clip_x1 ? clip_x1 : (x + w);
    int y1 = (y + h) > clip_y1 ? clip_y1 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int py = y0; py < y1; py++) {
        if (py < 0 || py >= 1080) continue;
        uint32_t *row = fb + (size_t)py * pitch;
        for (int px = x0; px < x1; px++) {
            if (px < 0 || px >= 1920) continue;
            row[px] = vbe_blend_pixel(color, row[px], alpha);
        }
    }
}

static int browser_str_width_1x(const char *s) {
    if (!s) return 0;
    int n = 0;
    while (s[n] != '\0') n++;
    return n > 0 ? (n * 7 - 1) : 0;
}

static void browser_draw_fitted_pill(uint32_t *fb, uint32_t pitch, int x, int y, int h,
                                     const char *label, uint32_t fill_col, uint32_t rim_col,
                                     uint32_t text_col, uint8_t alpha,
                                     int cx0, int cy0, int cx1, int cy1) {
    int pad_x = 8;
    int w = browser_str_width_1x(label) + pad_x * 2;
    if (w < 20) w = 20;
    int r = h / 2;
    if (r < 4) r = 4;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    int r2 = r * r;
    int outer2 = (r + 1) * (r + 1);

    for (int dy = 0; dy < h; dy++) {
        int py = y + dy;
        if (py < cy0 || py >= cy1 || py < 0 || py >= 1080) continue;
        uint32_t *row = fb + (size_t)py * pitch;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            if (px < cx0 || px >= cx1 || px < 0 || px >= 1920) continue;
            int cx = 0;
            if (dx < r) cx = r - dx;
            else if (dx >= w - r) cx = dx - (w - 1 - r);
            int cy = 0;
            if (dy < r) cy = r - dy;
            else if (dy >= h - r) cy = dy - (h - 1 - r);
            if (cx > 0 && cy > 0) {
                int d2 = cx * cx + cy * cy;
                if (d2 > outer2) continue;
                if (d2 > r2) {
                    row[px] = vbe_blend_pixel(rim_col, row[px], 150);
                    continue;
                }
            }
            uint32_t col = fill_col;
            uint8_t a = alpha;
            if (py == y || py == y + h - 1 || px == x || px == x + w - 1) {
                col = rim_col;
                a = 200;
            }
            row[px] = vbe_blend_pixel(col, row[px], a);
        }
    }

    int text_y = y + (h - 7) / 2;
    if (text_y < y + 2) text_y = y + 2;
    draw_str_clip(fb, pitch, x + pad_x, text_y, label, text_col, cx0, cy0, cx1, cy1);
}

static int browser_visible_height(void);
static int browser_total_content_height(void);
static int browser_max_scroll(void);
static void browser_scrollbar_rect(int *out_x, int *out_y1, int *out_y2);

void browser_render_content(void) {
    if (!browser_win.visible || browser_win.minimized) return;

    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    if (!fb) return;
    uint32_t pitch = vbe_get_pitch();

    int wx = browser_win.x;
    int wy = browser_win.y;
    int ww = browser_win.width;
    int wh = browser_win.height;

    int cx0 = wx + 6;
    int cy0 = wy + 30;
    int cx1 = wx + ww - 6;
    int cy1 = wy + wh - 6;

    /* Frosted dark-slate glass backdrop + cyan trim */
    browser_blend_rect(fb, pitch, cx0, cy0, cx1 - cx0, cy1 - cy0, cx0, cy0, cx1, cy1, 0x0F172A, 215);

    /* Address bar + Go button */
    int bar_y = cy0 + 6;
    int go_w = 54;
    int bar_w = (cx1 - cx0) - go_w - 20;
    browser_fill_rounded(fb, pitch, cx0 + 6, bar_y, bar_w, 24, 10, cx0, cy0, cx1, cy1, 0x1E293B);
    draw_str_clip(fb, pitch, cx0 + 14, bar_y + 8, url_input, 0xF8FAFC, cx0 + 10, cy0, cx0 + 6 + bar_w - 8, cy1);

    int go_x = cx0 + 12 + bar_w;
    browser_fill_rounded(fb, pitch, go_x, bar_y, go_w, 24, 11, cx0, cy0, cx1, cy1, 0x0284C7);
    draw_str_clip(fb, pitch, go_x + 18, bar_y + 8, "Go", 0xF8FAFC, cx0, cy0, cx1, cy1);

    /* Status line + text-fitted scroll pill */
    int st_y = bar_y + 29;
    browser_blend_rect(fb, pitch, cx0 + 6, st_y - 1, cx1 - cx0 - 12, 18, cx0, cy0, cx1, cy1, 0x1E293B, 145);
    browser_blend_rect(fb, pitch, cx0 + 6, st_y + 16, cx1 - cx0 - 12, 1, cx0, cy0, cx1, cy1, 0x38BDF8, 120);
    const char *hint_lbl = "[Up/Dn]";
    int hint_w = browser_str_width_1x(hint_lbl) + 16;
    int hint_x = cx1 - 8 - hint_w;
    if (hint_x < cx0 + 140) hint_x = cx0 + 140;
    draw_str_clip(fb, pitch, cx0 + 12, st_y + 4, status_line, 0x38BDF8, cx0, cy0, hint_x - 6, cy1);
    browser_draw_fitted_pill(fb, pitch, hint_x, st_y, 15, hint_lbl,
                             0x0F172A, 0x38BDF8, 0xBAE6FD, 210, cx0, cy0, cx1, cy1);

    /* HTML document pane */
    int body_top = st_y + 20;
    int body_bot = cy1 - 6;
    browser_fill_rounded(fb, pitch, cx0 + 6, body_top, cx1 - cx0 - 12, body_bot - body_top, 10,
                         cx0, cy0, cx1, cy1, 0x111827);

    int pane_left = cx0 + 12;
    int pane_right = cx1 - 24;
    int max_s = browser_max_scroll();
    if (scroll_y > max_s) scroll_y = max_s;
    int cur_y = body_top + 8 - scroll_y;

    for (int idx = 0; idx < html_item_count; idx++) {
        const BrowserItem *it = &html_items[idx];
        int x0 = pane_left + it->indent_px;

        if (it->kind == ITEM_HR) {
            fill_rect_clip(fb, pitch, x0, cur_y + 4, pane_right - x0, 2,
                           pane_left, body_top + 4, pane_right, body_bot - 4, it->color);
            cur_y += 14;
            continue;
        }

        if (it->kind == ITEM_MOSAIC) {
            static const uint32_t pal[8] = {
                0x0EA5E9, 0x38BDF8, 0xF59E0B, 0x10B981,
                0x6366F1, 0xEC4899, 0x14B8A6, 0xF97316
            };
            int mw = pane_right - x0;
            if (mw > 320) mw = 320;
            int cols = MOSAIC_COLS;
            int rows = MOSAIC_ROWS;
            int tile_w = mw / cols;
            if (tile_w < 6) tile_w = 6;
            int tile_h = 12;
            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols; c++) {
                    uint32_t col_px = it->has_mosaic_rgb
                        ? it->mosaic_rgb[r * cols + c]
                        : pal[(r * 3 + c * 5 + idx) & 7];
                    fill_rect_clip(fb, pitch, x0 + c * tile_w, cur_y + r * tile_h,
                                   tile_w - 2, tile_h - 2,
                                   pane_left, body_top + 4, pane_right, body_bot - 4, col_px);
                }
            }
            cur_y += rows * tile_h + 10;
            continue;
        }

        uint32_t item_col = it->color;
        if (item_col == 0x000000 ||
            (((item_col & 0xFF) < 0x48) &&
             (((item_col >> 8) & 0xFF) < 0x48) &&
             (((item_col >> 16) & 0xFF) < 0x48))) {
            item_col = (it->kind == ITEM_H1 || it->kind == ITEM_H2) ? 0x38BDF8 : 0xE2E8F0;
        }

        int scale = (it->kind == ITEM_H1) ? 2 : 1;
        int char_adv = 7 * scale;
        int line_h = (it->kind == ITEM_H1) ? 18 : ((it->kind == ITEM_H2) ? 14 : 11);
        int max_cols = (pane_right - x0) / char_adv;
        if (max_cols < 6) max_cols = 6;

        int col = 0;
        int line_y = cur_y;
        for (int c = 0; it->text[c] != '\0'; ) {
            if (it->text[c] == ' ') {
                if (col == 0) { c++; continue; }
                if (col >= max_cols) { line_y += line_h; col = 0; c++; continue; }
                draw_char_scaled_clip(fb, pitch, x0 + col * char_adv, line_y, scale,
                                      ' ', item_col,
                                      pane_left, body_top + 4, pane_right, body_bot - 4);
                col++; c++; continue;
            }
            int wlen = 0;
            while (it->text[c + wlen] != '\0' && it->text[c + wlen] != ' ') wlen++;
            if (col > 0 && col + wlen > max_cols && wlen <= max_cols) {
                line_y += line_h;
                col = 0;
            }
            for (int k = 0; k < wlen; k++) {
                if (col >= max_cols) { line_y += line_h; col = 0; }
                draw_char_scaled_clip(fb, pitch, x0 + col * char_adv, line_y, scale,
                                      it->text[c + k], item_col,
                                      pane_left, body_top + 4, pane_right, body_bot - 4);
                col++;
            }
            c += wlen;
        }

        cur_y = line_y + line_h + ((it->kind == ITEM_H1 || it->kind == ITEM_H2) ? 5 : 3);
    }

    int sb_x, sb_y1, sb_y2;
    browser_scrollbar_rect(&sb_x, &sb_y1, &sb_y2);
    int sb_w = 10;
    int sb_h = sb_y2 - sb_y1;
    if (sb_h >= 24) {
        fill_rect_clip(fb, pitch, sb_x, sb_y1, sb_w, sb_h, cx0, cy0, cx1, cy1, 0xE2E8F0);
        int total_h = browser_total_content_height();
        int vis_h = browser_visible_height();
        int thumb_h = (vis_h * sb_h) / (total_h > 0 ? total_h : 1);
        if (thumb_h < 24) thumb_h = 24;
        if (thumb_h > sb_h - 4) thumb_h = sb_h - 4;
        int travel = sb_h - thumb_h - 4;
        int thumb_y = sb_y1 + 2;
        if (max_s > 0 && travel > 0) {
            thumb_y = sb_y1 + 2 + ((scroll_y * travel) / max_s);
        }
        uint32_t thumb_col = dragging_browser_scrollbar ? 0x0284C7 : 0x64748B;
        fill_rect_clip(fb, pitch, sb_x + 1, thumb_y, sb_w - 2, thumb_h, cx0, cy0, cx1, cy1, thumb_col);
    }
}

static int browser_visible_height(void) {
    int wy = browser_win.y;
    int wh = browser_win.height;
    int cy0 = wy + 30;
    int cy1 = wy + wh - 6;
    int bar_y = cy0 + 6;
    int st_y = bar_y + 30;
    int body_top = st_y + 16;
    int body_bot = cy1 - 6;
    int vis = body_bot - body_top - 12;
    return vis > 24 ? vis : 24;
}

static int browser_total_content_height(void) {
    int wx = browser_win.x;
    int ww = browser_win.width;
    int cx0 = wx + 6;
    int cx1 = wx + ww - 6;
    int pane_left = cx0 + 12;
    int pane_right = cx1 - 28;
    int y = 8;

    for (int idx = 0; idx < html_item_count; idx++) {
        const BrowserItem *it = &html_items[idx];
        int x0 = pane_left + it->indent_px;
        if (it->kind == ITEM_HR) {
            y += 14;
            continue;
        }
        if (it->kind == ITEM_MOSAIC) {
            y += MOSAIC_ROWS * 12 + 10;
            continue;
        }
        int scale = (it->kind == ITEM_H1) ? 2 : 1;
        int char_adv = 7 * scale;
        int line_h = (it->kind == ITEM_H1) ? 18 : ((it->kind == ITEM_H2) ? 14 : 11);
        int max_cols = (pane_right - x0) / char_adv;
        if (max_cols < 6) max_cols = 6;

        int col = 0;
        int lines = 1;
        for (int c = 0; it->text[c] != '\0'; ) {
            if (it->text[c] == ' ') {
                if (col == 0) { c++; continue; }
                if (col >= max_cols) { lines++; col = 0; c++; continue; }
                col++; c++; continue;
            }
            int wlen = 0;
            while (it->text[c + wlen] != '\0' && it->text[c + wlen] != ' ') wlen++;
            if (col > 0 && col + wlen > max_cols && wlen <= max_cols) {
                lines++;
                col = 0;
            }
            for (int k = 0; k < wlen; k++) {
                if (col >= max_cols) { lines++; col = 0; }
                col++;
            }
            c += wlen;
        }
        y += lines * line_h + ((it->kind == ITEM_H1 || it->kind == ITEM_H2) ? 5 : 3);
    }
    return y + 8;
}

static int browser_max_scroll(void) {
    int total = browser_total_content_height();
    int vis = browser_visible_height();
    return total > vis ? (total - vis) : 0;
}

static void browser_scrollbar_rect(int *out_x, int *out_y1, int *out_y2) {
    int wx = browser_win.x;
    int wy = browser_win.y;
    int ww = browser_win.width;
    int wh = browser_win.height;
    int cx0 = wx + 6;
    int cy0 = wy + 30;
    int cx1 = wx + ww - 6;
    int cy1 = wy + wh - 6;
    int bar_y = cy0 + 6;
    int st_y = bar_y + 30;
    int body_top = st_y + 16;
    int body_bot = cy1 - 6;

    if (out_x) *out_x = cx1 - 18;
    if (out_y1) *out_y1 = body_top + 2;
    if (out_y2) *out_y2 = body_bot - 2;
    (void)cx0;
}

static void browser_set_scroll_pos(int pos_y, int sb_y1, int sb_y2) {
    int max_s = browser_max_scroll();
    if (max_s <= 0 || sb_y2 <= sb_y1) {
        scroll_y = 0;
        return;
    }
    int rel = pos_y - sb_y1;
    int span = sb_y2 - sb_y1;
    if (rel < 0) rel = 0;
    if (rel > span) rel = span;
    scroll_y = (rel * max_s) / span;
    if (scroll_y < 0) scroll_y = 0;
    if (scroll_y > max_s) scroll_y = max_s;
}

int browser_handle_scrollbar_click(int mx, int my) {
    if (!browser_win.visible || browser_win.minimized) return 0;
    int track_x, track_y1, track_y2;
    browser_scrollbar_rect(&track_x, &track_y1, &track_y2);
    if (mx >= track_x - 4 && mx <= track_x + 16 && my >= track_y1 && my <= track_y2) {
        dragging_browser_scrollbar = 1;
        browser_set_scroll_pos(my, track_y1, track_y2);
        return 1;
    }
    return 0;
}

int browser_handle_scrollbar_drag(int mx, int my, int mouse_down) {
    (void)mx;
    if (!mouse_down) {
        dragging_browser_scrollbar = 0;
        return 0;
    }
    if (!dragging_browser_scrollbar || !browser_win.visible || browser_win.minimized) {
        dragging_browser_scrollbar = 0;
        return 0;
    }
    int track_x, track_y1, track_y2;
    browser_scrollbar_rect(&track_x, &track_y1, &track_y2);
    browser_set_scroll_pos(my, track_y1, track_y2);
    return 1;
}

void browser_handle_input(char c) {
    if (c == '\n' || c == '\r') {
        browser_fetch_current_url();
        return;
    }
    if (c == '\b' || c == 127) {
        if (url_len > 0) {
            url_len--;
            url_input[url_len] = '\0';
        }
        return;
    }
    if (c == 0x50 || c == 0x52) {
        scroll_y -= 24;
        if (scroll_y < 0) scroll_y = 0;
        return;
    }
    if (c == 0x51 || c == 0x53) {
        int max_s = browser_max_scroll();
        scroll_y += 24;
        if (scroll_y > max_s) scroll_y = max_s;
        return;
    }
    if ((unsigned char)c >= 0x20U && (unsigned char)c <= 0x7EU) {
        if (url_len < (int)sizeof(url_input) - 1) {
            url_input[url_len++] = c;
            url_input[url_len] = '\0';
        }
    }
}

void browser_handle_click(int x, int y) {
    int wx = browser_win.x;
    int wy = browser_win.y;
    int ww = browser_win.width;
    int wh = browser_win.height;

    int cx0 = wx + 6;
    int cy0 = wy + 30;
    int cx1 = wx + ww - 6;
    int cy1 = wy + wh - 6;

    int bar_y = cy0 + 6;
    int go_w = 54;
    int bar_w = (cx1 - cx0) - go_w - 20;
    int go_x = cx0 + 12 + bar_w;

    if (x >= go_x && x <= go_x + go_w && y >= bar_y && y <= bar_y + 24) {
        browser_fetch_current_url();
        return;
    }

    int body_top = bar_y + 46;
    int body_bot = cy1 - 6;
    if (x >= cx0 + 6 && x <= cx1 - 6 && y >= body_top && y <= body_bot) {
        int mid = (body_top + body_bot) / 2;
        if (y > mid) {
            int max_s = browser_max_scroll();
            scroll_y += 36;
            if (scroll_y > max_s) scroll_y = max_s;
        } else {
            scroll_y -= 36;
            if (scroll_y < 0) scroll_y = 0;
        }
    }
}
