#include <stdint.h>
#include "../include/window.h"
#include "../include/vbe.h"
#include "../include/http.h"
#include "../include/sound.h"

Window browser_win;
static int browser_initialized = 0;

static char url_input[160] = "10.0.2.2/";
static int url_len = 9;
static char page_text[3072] = "Enter a port-80 host/path (e.g. 10.0.2.2/) and press Enter or click Go.";
static char status_line[96] = "Ready (HTTP port 80)";
static int scroll_y = 0;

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

static void draw_char_clip(uint32_t *fb, uint32_t pitch, int x, int y, char c, uint32_t color,
                           int clip_x0, int clip_y0, int clip_x1, int clip_y1) {
    for (int r = 0; r < 7; r++) {
        uint8_t bits = glyph_row(c, r);
        int py = y + r;
        if (py < clip_y0 || py >= clip_y1 || py < 0 || py >= 1080) continue;
        for (int col = 0; col < 5; col++) {
            if (bits & (1U << (4 - col))) {
                int px = x + col;
                if (px >= clip_x0 && px < clip_x1 && px >= 0 && px < 1920) {
                    fb[(uint32_t)py * pitch + (uint32_t)px] = color;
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
        draw_char_clip(fb, pitch, cx, y, s[i], color, clip_x0, clip_y0, clip_x1, clip_y1);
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

static int tag_causes_break(const char *t) {
    if (!t || !*t) return 0;
    char a = t[0], b = t[1], c = t[2];
    if (a >= 'A' && a <= 'Z') a = (char)(a + ('a' - 'A'));
    if (b >= 'A' && b <= 'Z') b = (char)(b + ('a' - 'A'));
    if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
    if (a == 'p' && (b == '>' || b == ' ' || b == '/')) return 1;
    if (a == 'b' && b == 'r') return 1;
    if (a == 'l' && b == 'i') return 1;
    if (a == 'h' && (b >= '1' && b <= '6')) return 1;
    if (a == 'd' && b == 'i' && c == 'v') return 1;
    if (a == '/' && (b == 'p' || b == 'h' || b == 'd' || b == 'l' || b == 't')) return 1;
    return 0;
}

static void strip_html_to_text(const char *src, char *dst, int dst_max) {
    int in_tag = 0;
    int o = 0;
    int prev_space = 0;
    for (int i = 0; src && src[i] != '\0' && o < dst_max - 1; i++) {
        char c = src[i];
        if (c == '<') {
            in_tag = 1;
            if (tag_causes_break(&src[i + 1]) && o > 0 && dst[o - 1] != '\n') {
                dst[o++] = '\n';
                prev_space = 0;
            } else if (o > 0 && dst[o - 1] != '\n' && !prev_space) {
                dst[o++] = ' ';
                prev_space = 1;
            }
            continue;
        }
        if (c == '>') {
            in_tag = 0;
            continue;
        }
        if (in_tag) continue;

        if (c == '\n') {
            if (o > 0 && dst[o - 1] != '\n') {
                dst[o++] = '\n';
                prev_space = 0;
            }
        } else if (c == ' ' || c == '\t') {
            if (!prev_space && o > 0 && dst[o - 1] != '\n') {
                dst[o++] = ' ';
                prev_space = 1;
            }
        } else if ((unsigned char)c >= 0x20U && (unsigned char)c <= 0x7EU) {
            dst[o++] = c;
            prev_space = 0;
        }
    }
    dst[o] = '\0';
}

static void parse_url_parts(const char *url, char *host_out, int host_max, char *path_out, int path_max) {
    const char *p = url ? url : "";
    if (p[0]=='h' && p[1]=='t' && p[2]=='t' && p[3]=='p' && p[4]==':' && p[5]=='/' && p[6]=='/') {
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
    int val = port > 0 ? port : 80;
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

static void browser_fetch_current_url(void) {
    char host[96];
    char path[192];
    char raw_body[3072];

    parse_url_parts(url_input, host, (int)sizeof(host), path, (int)sizeof(path));
    int port = extract_host_and_port(host, (int)sizeof(host), HTTP_DEFAULT_PORT);
    if (host[0] == '\0') {
        set_status("Invalid host");
        sound_play_error_beep();
        return;
    }

    char status_buf[96];
    format_port_status(status_buf, (int)sizeof(status_buf), "Fetching (HTTP:", port);
    set_status(status_buf);
    scroll_y = 0;

    int n = http_get_request_ex(host, port, path, HTTP_DEFAULT_USER_AGENT,
                               raw_body, (int)sizeof(raw_body));
    if (n < 0) {
        set_status("HTTP request failed");
        sound_play_error_beep();
        int k = 0;
        const char *err = "Could not connect over TCP. Check host, port, or Python server.";
        while (err[k] && k < (int)sizeof(page_text) - 1) {
            page_text[k] = err[k];
            k++;
        }
        page_text[k] = '\0';
        return;
    }

    strip_html_to_text(raw_body, page_text, (int)sizeof(page_text));
    if (page_text[0] == '\0') {
        const char *empty_msg = "(Empty response body)";
        int k = 0;
        while (empty_msg[k] && k < (int)sizeof(page_text) - 1) {
            page_text[k] = empty_msg[k];
            k++;
        }
        page_text[k] = '\0';
    }
    format_port_status(status_buf, (int)sizeof(status_buf), "Loaded (HTTP:", port);
    set_status(status_buf);
    sound_play_notify();
}

void browser_init(void) {
    if (!browser_initialized) {
        window_create(&browser_win, 180, 120, 680, 440, "Strata Browser - Port 80");
        browser_win.visible = 0;
        browser_win.minimized = 0;
        browser_initialized = 1;
    }
}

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

    /* Background */
    fill_rect_clip(fb, pitch, cx0, cy0, cx1 - cx0, cy1 - cy0, cx0, cy0, cx1, cy1, 0x0F172A);

    /* Address bar + Go button */
    int bar_y = cy0 + 6;
    int go_w = 54;
    int bar_w = (cx1 - cx0) - go_w - 20;
    fill_rect_clip(fb, pitch, cx0 + 6, bar_y, bar_w, 24, cx0, cy0, cx1, cy1, 0x1E293B);
    draw_str_clip(fb, pitch, cx0 + 12, bar_y + 8, url_input, 0xF8FAFC, cx0 + 8, cy0, cx0 + 6 + bar_w - 6, cy1);

    int go_x = cx0 + 12 + bar_w;
    fill_rect_clip(fb, pitch, go_x, bar_y, go_w, 24, cx0, cy0, cx1, cy1, 0x0284C7);
    draw_str_clip(fb, pitch, go_x + 18, bar_y + 8, "Go", 0xFFFFFF, cx0, cy0, cx1, cy1);

    /* Status line */
    int st_y = bar_y + 30;
    draw_str_clip(fb, pitch, cx0 + 8, st_y, status_line, 0x38BDF8, cx0, cy0, cx1 - 90, cy1);
    draw_str_clip(fb, pitch, cx1 - 88, st_y, "[Up/Dn]", 0x94A3B8, cx0, cy0, cx1, cy1);

    /* Page body pane */
    int body_top = st_y + 16;
    int body_bot = cy1 - 6;
    fill_rect_clip(fb, pitch, cx0 + 6, body_top, cx1 - cx0 - 12, body_bot - body_top,
                   cx0, cy0, cx1, cy1, 0xFFFFFF);

    int text_left = cx0 + 12;
    int text_right = cx1 - 14;
    int max_chars_per_line = (text_right - text_left) / 7;
    if (max_chars_per_line < 8) max_chars_per_line = 8;

    int cur_y = body_top + 8 - scroll_y;
    int col = 0;
    for (int i = 0; page_text[i] != '\0'; i++) {
        char ch = page_text[i];
        if (ch == '\n') {
            cur_y += 11;
            col = 0;
            continue;
        }
        if (col >= max_chars_per_line) {
            cur_y += 11;
            col = 0;
        }
        draw_char_clip(fb, pitch, text_left + col * 7, cur_y, ch, 0x0F172A,
                       text_left, body_top + 4, text_right, body_bot - 4);
        col++;
    }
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
    /* Optional quick scroll keys when not typing URL */
    if (c == 0x50 || c == 0x52) { /* Up arrow scan/code fallback */
        scroll_y -= 22;
        if (scroll_y < 0) scroll_y = 0;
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
            scroll_y += 33;
        } else {
            scroll_y -= 33;
            if (scroll_y < 0) scroll_y = 0;
        }
    }
}
