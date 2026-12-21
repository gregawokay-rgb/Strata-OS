#include "../include/http.h"
#include "../include/tls12.h"
#include "../include/socket.h"
#include "../include/net.h"
#include "../include/terminal.h"
#include <stdint.h>

#ifndef HTTPS_DEFAULT_PORT
#define HTTPS_DEFAULT_PORT 443
#endif

typedef struct tls_session tls_session_t;

__attribute__((weak)) tls_session_t *tls_session_open(int sockfd, const char *sni_host) {
    (void)sockfd;
    (void)sni_host;
    terminal_print("[HTTPS] TLS 1.2 session layer not linked yet.\n");
    return 0;
}

__attribute__((weak)) int tls_session_send(tls_session_t *tls, const void *buf, int len) {
    (void)tls;
    (void)buf;
    (void)len;
    return -1;
}

__attribute__((weak)) int tls_session_recv(tls_session_t *tls, void *buf, int len) {
    (void)tls;
    (void)buf;
    (void)len;
    return -1;
}

__attribute__((weak)) void tls_session_close(tls_session_t *tls) {
    (void)tls;
}

#define HTTP_REQ_BUF_BYTES  512
#define HTTP_RAW_BUF_BYTES  16384
#define HTTP_MAX_REDIRECTS  3

static unsigned short htons_local(unsigned short port) {
    return (unsigned short)((port >> 8) | (port << 8));
}

static char to_lower_ascii(char c) {
    if (c >= 'A' && c <= 'Z') return (char)(c + ('a' - 'A'));
    return c;
}

static int str_eq_ci_n(const char *a, const char *b, int n) {
    for (int i = 0; i < n; i++) {
        if (to_lower_ascii(a[i]) != to_lower_ascii(b[i])) return 0;
    }
    return 1;
}

static int contains_ci(const char *haystack, const char *needle) {
    if (!haystack || !needle || needle[0] == '\0') return 0;
    int nlen = 0;
    while (needle[nlen] != '\0') nlen++;
    for (int i = 0; haystack[i] != '\0'; i++) {
        if (str_eq_ci_n(&haystack[i], needle, nlen)) return 1;
    }
    return 0;
}

static void copy_str(char *dst, int cap, const char *src) {
    if (!dst || cap <= 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    int i = 0;
    while (src[i] != '\0' && i < cap - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void append_str(char *dst, int *pos, int cap, const char *src) {
    if (!dst || !pos || !src) return;
    for (int i = 0; src[i] != '\0' && *pos < cap - 1; i++) {
        dst[(*pos)++] = src[i];
    }
    dst[*pos] = '\0';
}

static void append_str_lower(char *dst, int *pos, int cap, const char *src) {
    if (!dst || !pos || !src) return;
    for (int i = 0; src[i] != '\0' && *pos < cap - 1; i++) {
        dst[(*pos)++] = to_lower_ascii(src[i]);
    }
    dst[*pos] = '\0';
}

static void append_encoded_path(char *dst, int *pos, int cap, const char *path) {
    if (!dst || !pos || !path) return;
    if (path[0] != '/') {
        append_str(dst, pos, cap, "/");
    }
    for (int i = 0; path[i] != '\0' && *pos < cap - 1; i++) {
        unsigned char c = (unsigned char)path[i];
        if (c == ' ') {
            if (*pos + 3 < cap) {
                dst[(*pos)++] = '%';
                dst[(*pos)++] = '2';
                dst[(*pos)++] = '0';
            }
        } else if (c > 0x20U && c < 0x7FU) {
            dst[(*pos)++] = (char)c;
        }
    }
    dst[*pos] = '\0';
}

static int http_fetch_raw_tls(const char *host, int port, const char *path,
                              const char *user_agent, int use_tls,
                              char *raw_out, int raw_max) {
    int default_port = use_tls ? HTTPS_DEFAULT_PORT : HTTP_DEFAULT_PORT;
    if (!host || !path || !raw_out || raw_max <= 1) return -1;
    if (port <= 0 || port > 65535) port = default_port;
    const char *ua = (user_agent && user_agent[0] != '\0') ? user_agent : HTTP_DEFAULT_USER_AGENT;

    uint32_t target_ip = 0;
    if (net_resolve_ipv4(host, &target_ip) < 0) {
        terminal_print(use_tls ? "[HTTPS] DNS/IP resolution failed.\n" : "[HTTP] DNS/IP resolution failed.\n");
        return -1;
    }

    char ip_dbg[64];
    unsigned int octs[4] = {(target_ip >> 24) & 0xFFU, (target_ip >> 16) & 0xFFU,
                            (target_ip >> 8) & 0xFFU, target_ip & 0xFFU};
    int k = 0;
    const char *pfx = use_tls ? "[HTTPS] Connecting to " : "[HTTP] Connecting to ";
    for (int i = 0; pfx[i] && k < (int)sizeof(ip_dbg) - 1; i++) ip_dbg[k++] = pfx[i];
    for (int i = 0; host[i] && k < (int)sizeof(ip_dbg) - 1; i++) ip_dbg[k++] = host[i];
    if (k < (int)sizeof(ip_dbg) - 1) ip_dbg[k++] = ' ';
    if (k < (int)sizeof(ip_dbg) - 1) ip_dbg[k++] = '(';
    for (int oi = 0; oi < 4; oi++) {
        char dig[4];
        int dl = 0;
        unsigned int v = octs[oi];
        do {
            dig[dl++] = (char)('0' + (v % 10U));
            v /= 10U;
        } while (v > 0U && dl < 3);
        for (int di = dl - 1; di >= 0 && k < (int)sizeof(ip_dbg) - 1; di--) ip_dbg[k++] = dig[di];
        if (oi < 3 && k < (int)sizeof(ip_dbg) - 1) ip_dbg[k++] = '.';
    }
    if (k < (int)sizeof(ip_dbg) - 1) ip_dbg[k++] = ')';
    if (k < (int)sizeof(ip_dbg) - 1) ip_dbg[k++] = '\n';
    ip_dbg[k] = '\0';
    terminal_print(ip_dbg);

    int sock = socket_create(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) return -1;

    struct sockaddr_in dest;
    for (unsigned int i = 0; i < sizeof(dest.sin_zero); i++) dest.sin_zero[i] = 0;
    dest.sin_family = AF_INET;
    dest.sin_port = htons_local((unsigned short)port);
    dest.sin_addr = target_ip;

    if (socket_connect(sock, &dest, (int)sizeof(dest)) < 0) {
        socket_close(sock);
        terminal_print(use_tls ? "[HTTPS] TCP connect timed out or refused.\n" : "[HTTP] TCP connect timed out or refused.\n");
        return -1;
    }

    tls_session_t *tls = 0;
    if (use_tls) {
        tls = tls_session_open(sock, host);
        if (!tls) {
            socket_close(sock);
            return -1;
        }
    }

    char request[HTTP_REQ_BUF_BYTES];
    int len = 0;
    append_str(request, &len, (int)sizeof(request), "GET ");
    append_encoded_path(request, &len, (int)sizeof(request), path);
    append_str(request, &len, (int)sizeof(request), " HTTP/1.1\r\nHost: ");
    append_str_lower(request, &len, (int)sizeof(request), host);
    append_str(request, &len, (int)sizeof(request), "\r\nUser-Agent: ");
    append_str(request, &len, (int)sizeof(request), ua);
    append_str(request, &len, (int)sizeof(request), "\r\nConnection: close\r\n\r\n");

    int sent = use_tls ? tls_session_send(tls, request, len) : socket_send(sock, request, len, 0);
    if (sent <= 0) {
        if (use_tls) tls_session_close(tls);
        socket_close(sock);
        return -1;
    }

    int total_bytes = 0;
    while (total_bytes < raw_max - 1) {
        int chunk = use_tls
            ? tls_session_recv(tls, raw_out + total_bytes, raw_max - 1 - total_bytes)
            : socket_recv(sock, raw_out + total_bytes, raw_max - 1 - total_bytes, 0);
        if (chunk <= 0) break;
        total_bytes += chunk;
    }
    raw_out[total_bytes] = '\0';

    if (use_tls) tls_session_close(tls);
    socket_close(sock);
    return total_bytes;
}

static int find_header_end_idx(const char *raw_stream, int total_bytes) {
    if (!raw_stream) return -1;
    for (int i = 0; i + 3 < total_bytes; i++) {
        if (raw_stream[i] == '\r' && raw_stream[i + 1] == '\n' &&
            raw_stream[i + 2] == '\r' && raw_stream[i + 3] == '\n') {
            return i + 4;
        }
    }
    return -1;
}

static const char *find_http_body(const char *raw_stream, int total_bytes) {
    int idx = find_header_end_idx(raw_stream, total_bytes);
    return (idx >= 0) ? &raw_stream[idx] : raw_stream;
}

static int parse_http_status_code(const char *raw_stream, int total_bytes) {
    if (!raw_stream || total_bytes < 12) return 0;
    if (!str_eq_ci_n(raw_stream, "HTTP/", 5)) return 0;
    int i = 5;
    while (i < total_bytes && raw_stream[i] != ' ' && raw_stream[i] != '\r' && raw_stream[i] != '\n') {
        i++;
    }
    while (i < total_bytes && raw_stream[i] == ' ') i++;
    int code = 0;
    while (i < total_bytes && raw_stream[i] >= '0' && raw_stream[i] <= '9') {
        code = code * 10 + (raw_stream[i] - '0');
        i++;
    }
    return code;
}

static int extract_location_header(const char *headers, int hdr_len, char *loc_out, int loc_max) {
    if (!headers || hdr_len <= 0 || !loc_out || loc_max <= 1) return 0;
    int i = 0;
    while (i < hdr_len) {
        int line_start = i;
        while (i < hdr_len && headers[i] != '\n') i++;
        int line_end = i;
        if (line_end > line_start && headers[line_end - 1] == '\r') line_end--;
        int llen = line_end - line_start;
        if (llen > 9 && str_eq_ci_n(&headers[line_start], "location:", 9)) {
            int p = line_start + 9;
            while (p < line_end && (headers[p] == ' ' || headers[p] == '\t')) p++;
            int o = 0;
            while (p < line_end && o < loc_max - 1) {
                loc_out[o++] = headers[p++];
            }
            loc_out[o] = '\0';
            return o > 0;
        }
        if (i < hdr_len && headers[i] == '\n') i++;
    }
    return 0;
}

static int extract_date_header(const char *headers, int hdr_len, char *date_out, int date_max) {
    if (!headers || hdr_len <= 0 || !date_out || date_max <= 1) return 0;
    int i = 0;
    while (i < hdr_len) {
        int line_start = i;
        while (i < hdr_len && headers[i] != '\n') i++;
        int line_end = i;
        if (line_end > line_start && headers[line_end - 1] == '\r') line_end--;
        int llen = line_end - line_start;
        if (llen > 5 && str_eq_ci_n(&headers[line_start], "date:", 5)) {
            int pos = line_start + 5;
            while (pos < line_end && (headers[pos] == ' ' || headers[pos] == '\t')) pos++;
            int o = 0;
            while (pos < line_end && o < date_max - 1) {
                date_out[o++] = headers[pos++];
            }
            date_out[o] = '\0';
            return o > 0;
        }
        if (i < hdr_len && headers[i] == '\n') i++;
    }
    return 0;
}

static int fetch_http_date_header(const char *host, int port, const char *path,
                                  const char *user_agent, char *date_out, int date_max) {
    if (!host || !path || !date_out || date_max <= 1) return 0;
    char raw_stream[HTTP_RAW_BUF_BYTES];
    int total_bytes = http_fetch_raw_tls(host, port, path, user_agent, 0, raw_stream, (int)sizeof(raw_stream));
    if (total_bytes <= 0) return 0;
    int hdr_end = find_header_end_idx(raw_stream, total_bytes);
    if (hdr_end <= 0) return 0;
    return extract_date_header(raw_stream, hdr_end, date_out, date_max);
}

static int decode_chunked_body(const char *src, int src_len, char *dst, int dst_max) {
    int pos = 0;
    int out = 0;
    while (pos < src_len && out < dst_max - 1) {
        int chunk_size = 0;
        int got_hex = 0;
        while (pos < src_len) {
            char c = src[pos];
            int val = -1;
            if (c >= '0' && c <= '9') val = c - '0';
            else if (c >= 'a' && c <= 'f') val = 10 + (c - 'a');
            else if (c >= 'A' && c <= 'F') val = 10 + (c - 'A');
            if (val >= 0) {
                chunk_size = (chunk_size << 4) | val;
                got_hex = 1;
                pos++;
            } else {
                break;
            }
        }
        if (!got_hex) {
            while (pos < src_len && out < dst_max - 1) {
                dst[out++] = src[pos++];
            }
            break;
        }
        while (pos < src_len && src[pos] != '\n') pos++;
        if (pos < src_len && src[pos] == '\n') pos++;

        if (chunk_size == 0) break;

        for (int i = 0; i < chunk_size && pos < src_len && out < dst_max - 1; i++) {
            dst[out++] = src[pos++];
        }
        while (pos < src_len && (src[pos] == '\r' || src[pos] == '\n')) pos++;
    }
    dst[out] = '\0';
    return out;
}

int http_get_raw_body_ex(const char *host, int port, const char *path,
                         const char *user_agent, uint8_t *out_buf, int max_len) {
    if (!host || !path || !out_buf || max_len <= 0) return -1;

    char cur_host[128];
    char cur_path[256];
    int cur_port = (port > 0 && port <= 65535) ? port : HTTP_DEFAULT_PORT;

    copy_str(cur_host, (int)sizeof(cur_host), host);
    copy_str(cur_path, (int)sizeof(cur_path), path);

    char raw_stream[HTTP_RAW_BUF_BYTES];
    int total_bytes = -1;
    int hdr_end = -1;

    for (int hop = 0; hop <= HTTP_MAX_REDIRECTS; hop++) {
        total_bytes = http_fetch_raw_tls(cur_host, cur_port, cur_path, user_agent, 0,
                                         raw_stream, (int)sizeof(raw_stream));
        if (total_bytes < 0) return -1;
        if (total_bytes == 0) return 0;

        int status = parse_http_status_code(raw_stream, total_bytes);
        hdr_end = find_header_end_idx(raw_stream, total_bytes);
        char loc[256];
        if ((status == 301 || status == 302 || status == 307 || status == 308) &&
            hdr_end > 0 && extract_location_header(raw_stream, hdr_end, loc, (int)sizeof(loc))) {
            if (loc[0] == '/') {
                copy_str(cur_path, (int)sizeof(cur_path), loc);
                continue;
            }
            const char *lp = loc;
            if (str_eq_ci_n(lp, "http://", 7)) {
                lp += 7;
                int nh = 0;
                while (*lp != '\0' && *lp != '/' && *lp != ':' && nh < (int)sizeof(cur_host) - 1) {
                    cur_host[nh++] = *lp++;
                }
                cur_host[nh] = '\0';
                cur_port = HTTP_DEFAULT_PORT;
                if (*lp == ':') {
                    lp++;
                    int prt = 0;
                    while (*lp >= '0' && *lp <= '9') {
                        prt = prt * 10 + (*lp - '0');
                        lp++;
                    }
                    if (prt > 0 && prt <= 65535) cur_port = prt;
                }
                int np = 0;
                if (*lp == '/') {
                    while (*lp != '\0' && np < (int)sizeof(cur_path) - 1) {
                        cur_path[np++] = *lp++;
                    }
                } else {
                    cur_path[np++] = '/';
                }
                cur_path[np] = '\0';
                continue;
            }
            return -1;
        }
        break;
    }

    const char *body = find_http_body(raw_stream, total_bytes);
    int body_len = (hdr_end >= 0 && hdr_end <= total_bytes) ? (total_bytes - hdr_end) : total_bytes;
    int is_chunked = (hdr_end > 0) && contains_ci(raw_stream, "transfer-encoding: chunked");

    char decoded_body[HTTP_RAW_BUF_BYTES];
    const char *src_text = body;
    int src_len = body_len;
    if (is_chunked && body_len > 0) {
        src_len = decode_chunked_body(body, body_len, decoded_body, (int)sizeof(decoded_body));
        src_text = decoded_body;
    }

    int copy_n = src_len < max_len ? src_len : max_len;
    for (int i = 0; i < copy_n; i++) {
        out_buf[i] = (uint8_t)src_text[i];
    }
    return copy_n;
}

int http_get_request_tls_ex(const char *host, int port, const char *path,
                            const char *user_agent, int use_tls,
                            char *out_buf, int max_len) {
    if (!host || !path || !out_buf || max_len <= 1) return -1;

    char cur_host[128];
    char cur_path[256];
    int cur_use_tls = use_tls ? 1 : ((port == 443 || port == 8443) ? 1 : 0);
    int cur_port = (port > 0 && port <= 65535)
        ? port
        : (cur_use_tls ? HTTPS_DEFAULT_PORT : HTTP_DEFAULT_PORT);

    copy_str(cur_host, (int)sizeof(cur_host), host);
    copy_str(cur_path, (int)sizeof(cur_path), path);

    char raw_stream[HTTP_RAW_BUF_BYTES];
    int total_bytes = -1;
    int hdr_end = -1;

    for (int hop = 0; hop <= HTTP_MAX_REDIRECTS; hop++) {
        total_bytes = http_fetch_raw_tls(cur_host, cur_port, cur_path, user_agent, cur_use_tls,
                                         raw_stream, (int)sizeof(raw_stream));
        if (total_bytes == 0) {
            total_bytes = http_fetch_raw_tls(cur_host, cur_port, cur_path, user_agent, cur_use_tls,
                                             raw_stream, (int)sizeof(raw_stream));
        }
        if (total_bytes < 0) return -1;
        if (total_bytes == 0) {
            terminal_print("[HTTP] Connected, 0 response bytes received.\n");
            out_buf[0] = '\0';
            return 0;
        }

        int status = parse_http_status_code(raw_stream, total_bytes);
        hdr_end = find_header_end_idx(raw_stream, total_bytes);
        char loc[256];
        if ((status == 301 || status == 302 || status == 307 || status == 308) &&
            hdr_end > 0 && extract_location_header(raw_stream, hdr_end, loc, (int)sizeof(loc))) {
            if (loc[0] == '/') {
                copy_str(cur_path, (int)sizeof(cur_path), loc);
                continue;
            }
            const char *lp = loc;
            int next_tls = -1;
            if (str_eq_ci_n(lp, "https://", 8)) {
                lp += 8;
                next_tls = 1;
            } else if (str_eq_ci_n(lp, "http://", 7)) {
                lp += 7;
                next_tls = 0;
            }
            if (next_tls >= 0) {
                int nh = 0;
                while (*lp != '\0' && *lp != '/' && *lp != ':' && nh < (int)sizeof(cur_host) - 1) {
                    cur_host[nh++] = *lp++;
                }
                cur_host[nh] = '\0';
                cur_use_tls = next_tls;
                cur_port = cur_use_tls ? HTTPS_DEFAULT_PORT : HTTP_DEFAULT_PORT;
                if (*lp == ':') {
                    lp++;
                    int prt = 0;
                    while (*lp >= '0' && *lp <= '9') {
                        prt = prt * 10 + (*lp - '0');
                        lp++;
                    }
                    if (prt > 0 && prt <= 65535) cur_port = prt;
                }
                int np = 0;
                if (*lp == '/') {
                    while (*lp != '\0' && np < (int)sizeof(cur_path) - 1) {
                        cur_path[np++] = *lp++;
                    }
                } else {
                    cur_path[np++] = '/';
                }
                cur_path[np] = '\0';
                continue;
            }
            return -1;
        }
        break;
    }

const char *body = find_http_body(raw_stream, total_bytes);
    int body_len = (hdr_end >= 0 && hdr_end <= total_bytes) ? (total_bytes - hdr_end) : total_bytes;
    int is_chunked = (hdr_end > 0) && contains_ci(raw_stream, "transfer-encoding: chunked");

    char decoded_body[HTTP_RAW_BUF_BYTES];
    const char *src_text = body;
    int src_len = body_len;
    if (is_chunked && body_len > 0) {
        src_len = decode_chunked_body(body, body_len, decoded_body, (int)sizeof(decoded_body));
        src_text = decoded_body;
    }

    int o = 0;
    int prev_space = 0;
    for (int idx = 0; idx < src_len && src_text[idx] != '\0' && o < max_len - 1; idx++) {
        unsigned char ch = (unsigned char)src_text[idx];
        if (ch == '\r') continue;
        if (ch == '\n') {
            if (o > 0 && out_buf[o - 1] != '\n') {
                out_buf[o++] = '\n';
                prev_space = 0;
            }
        } else if (ch == ' ' || ch == '\t') {
            if (!prev_space && o > 0 && out_buf[o - 1] != '\n') {
                out_buf[o++] = ' ';
                prev_space = 1;
            }
        } else if (ch >= 0x20U && ch <= 0x7EU) {
            out_buf[o++] = (char)ch;
            prev_space = 0;
        }
    }
    while (o > 0 && (out_buf[o - 1] == ' ' || out_buf[o - 1] == '\n')) {
        o--;
    }
    out_buf[o] = '\0';

    terminal_print("[HTTP] Response parsed: ");
    terminal_print(out_buf);
    terminal_print("\n");

    return o;
}

int http_get_request_ex(const char *host, int port, const char *path,
                        const char *user_agent, char *out_buf, int max_len) {
    return http_get_request_tls_ex(host, port, path, user_agent, 0, out_buf, max_len);
}

int http_get_request(const char *host, const char *path, char *out_buf, int max_len) {
    return http_get_request_ex(host, HTTP_DEFAULT_PORT, path, HTTP_DEFAULT_USER_AGENT, out_buf, max_len);
}

int http_fetch_live_date_and_place_ex(const char *date_host, const char *date_path,
                                      const char *place_host, const char *place_path,
                                      const char *user_agent, int port,
                                      char *date_buf, int date_max,
                                      char *place_buf, int place_max) {
    int got_date = 0;
    int got_place = 0;
    const char *ph = (place_host && place_host[0] != '\0') ? place_host : HTTP_DEFAULT_PLACE_HOST;
    const char *pp = (place_path && place_path[0] != '\0') ? place_path : HTTP_DEFAULT_PLACE_PATH;

    if (date_buf && date_max > 1) {
        date_buf[0] = '\0';
        const char *dh = (date_host && date_host[0] != '\0') ? date_host : HTTP_DEFAULT_DATE_HOST;
        const char *dp = (date_path && date_path[0] != '\0') ? date_path : HTTP_DEFAULT_DATE_PATH;
        int use_default_date = 0;
        const char *t = HTTP_DEFAULT_DATE_HOST;
        int k = 0;
        while (t[k] != '\0' && dh[k] == t[k]) k++;
        if (t[k] == '\0' && dh[k] == '\0') use_default_date = 1;

        if (use_default_date) {
            if (fetch_http_date_header(ph, port, pp, user_agent, date_buf, date_max) > 0) {
                got_date = 1;
            }
        } else if (http_get_request_ex(dh, port, dp, user_agent, date_buf, date_max) > 0) {
            got_date = 1;
        }
    }

    if (place_buf && place_max > 1) {
        place_buf[0] = '\0';
        if (http_get_request_ex(ph, port, pp, user_agent, place_buf, place_max) > 0) {
            got_place = 1;
        }
    }

    return (got_date || got_place) ? 0 : -1;
}

int http_fetch_live_date_and_place(char *date_buf, int date_max, char *place_buf, int place_max) {
    return http_fetch_live_date_and_place_ex(HTTP_DEFAULT_DATE_HOST, HTTP_DEFAULT_DATE_PATH,
                                          HTTP_DEFAULT_PLACE_HOST, HTTP_DEFAULT_PLACE_PATH,
                                          HTTP_DEFAULT_USER_AGENT, HTTP_DEFAULT_PORT,
                                          date_buf, date_max, place_buf, place_max);
}

int http_fetch_port80_query(const char *query_path, char *out_buf, int max_len) {
    if (!out_buf || max_len <= 1) return -1;
    const char *path = (query_path && query_path[0] != '\0') ? query_path : HTTP_DEFAULT_WEATHER_PATH;
    return http_get_request_ex(HTTP_DEFAULT_WEATHER_HOST, HTTP_DEFAULT_PORT, path,
                               HTTP_DEFAULT_USER_AGENT, out_buf, max_len);
}
