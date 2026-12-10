#include "../include/http.h"
#include "../include/socket.h"
#include "../include/net.h"
#include "../include/terminal.h"
#include <stdint.h>

#define HTTP_REQ_BUF_BYTES  512
#define HTTP_RAW_BUF_BYTES  1024

static unsigned short htons_local(unsigned short port) {
    return (unsigned short)((port >> 8) | (port << 8));
}

static void append_str(char *dst, int *pos, int cap, const char *src) {
    if (!dst || !pos || !src) return;
    for (int i = 0; src[i] != '\0' && *pos < cap - 1; i++) {
        dst[(*pos)++] = src[i];
    }
}

static int http_fetch_raw(const char *host, int port, const char *path,
                          const char *user_agent, char *raw_out, int raw_max) {
    if (!host || !path || !raw_out || raw_max <= 1) return -1;
    if (port <= 0 || port > 65535) port = HTTP_DEFAULT_PORT;
    const char *ua = (user_agent && user_agent[0] != '\0') ? user_agent : HTTP_DEFAULT_USER_AGENT;

    uint32_t target_ip = 0;
    if (net_resolve_ipv4(host, &target_ip) < 0) {
        terminal_print("[HTTP] DNS/IP resolution failed.\n");
        return -1;
    }

    int sock = socket_create(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) return -1;

    struct sockaddr_in dest;
    for (unsigned int i = 0; i < sizeof(dest.sin_zero); i++) dest.sin_zero[i] = 0;
    dest.sin_family = AF_INET;
    dest.sin_port = htons_local((unsigned short)port);
    dest.sin_addr = target_ip;

    if (socket_connect(sock, &dest, (int)sizeof(dest)) < 0) {
        socket_close(sock);
        terminal_print("[HTTP] TCP connect timed out or refused.\n");
        return -1;
    }

    char request[HTTP_REQ_BUF_BYTES];
    int len = 0;
    append_str(request, &len, (int)sizeof(request), "GET ");
    append_str(request, &len, (int)sizeof(request), path);
    append_str(request, &len, (int)sizeof(request), " HTTP/1.1\r\nHost: ");
    append_str(request, &len, (int)sizeof(request), host);
    append_str(request, &len, (int)sizeof(request), "\r\nUser-Agent: ");
    append_str(request, &len, (int)sizeof(request), ua);
    append_str(request, &len, (int)sizeof(request), "\r\nConnection: close\r\n\r\n");
    request[len] = '\0';

    if (socket_send(sock, request, len, 0) <= 0) {
        socket_close(sock);
        return -1;
    }

    int total_bytes = 0;
    while (total_bytes < raw_max - 1) {
        int chunk = socket_recv(sock, raw_out + total_bytes, raw_max - 1 - total_bytes, 0);
        if (chunk <= 0) break;
        total_bytes += chunk;
    }
    raw_out[total_bytes] = '\0';
    socket_close(sock);
    return total_bytes;
}

static const char *find_http_body(const char *raw_stream, int total_bytes) {
    if (!raw_stream) return "";
    for (int i = 0; i + 3 < total_bytes; i++) {
        if (raw_stream[i] == '\r' && raw_stream[i + 1] == '\n' &&
            raw_stream[i + 2] == '\r' && raw_stream[i + 3] == '\n') {
            return &raw_stream[i + 4];
        }
    }
    return raw_stream;
}

int http_get_request_ex(const char *host, int port, const char *path,
                        const char *user_agent, char *out_buf, int max_len) {
    if (!host || !path || !out_buf || max_len <= 1) return -1;

    char raw_stream[HTTP_RAW_BUF_BYTES];
    int total_bytes = http_fetch_raw(host, port, path, user_agent, raw_stream, (int)sizeof(raw_stream));
    if (total_bytes < 0) return -1;

    if (total_bytes == 0) {
        terminal_print("[HTTP] Connected, 0 response bytes received.\n");
        out_buf[0] = '\0';
        return 0;
    }

    const char *body = find_http_body(raw_stream, total_bytes);

    int o = 0;
    int prev_space = 0;
    for (int idx = 0; body[idx] != '\0' && body[idx] != '\r' && body[idx] != '\n' && o < max_len - 1; idx++) {
        unsigned char ch = (unsigned char)body[idx];
        if (ch == ' ') {
            if (!prev_space && o > 0) {
                out_buf[o++] = ' ';
                prev_space = 1;
            }
        } else if (ch >= 0x20U && ch <= 0x7EU) {
            out_buf[o++] = (char)ch;
            prev_space = 0;
        }
    }
    while (o > 0 && out_buf[o - 1] == ' ') {
        o--;
    }
    out_buf[o] = '\0';

    terminal_print("[HTTP] Response parsed: ");
    terminal_print(out_buf);
    terminal_print("\n");

    return o;
}

int http_get_request(const char *host, const char *path, char *out_buf, int max_len) {
    return http_get_request_ex(host, HTTP_DEFAULT_PORT, path, HTTP_DEFAULT_USER_AGENT, out_buf, max_len);
}

static int extract_http_date_header(const char *raw_stream, char *date_buf, int date_max) {
    if (!raw_stream || !date_buf || date_max <= 1) return 0;
    const char *p = raw_stream;
    while (*p != '\0') {
        if ((p == raw_stream || (p[-1] == '\n')) &&
            ((p[0] == 'D' || p[0] == 'd') &&
             (p[1] == 'a' || p[1] == 'A') &&
             (p[2] == 't' || p[2] == 'T') &&
             (p[3] == 'e' || p[3] == 'E') &&
             p[4] == ':')) {
            const char *val = p + 5;
            while (*val == ' ' || *val == '\t') val++;
            int o = 0;
            while (*val != '\0' && *val != '\r' && *val != '\n' && o < date_max - 1) {
                unsigned char ch = (unsigned char)*val++;
                if (ch >= 0x20U && ch <= 0x7EU) {
                    date_buf[o++] = (char)ch;
                }
            }
            while (o > 0 && date_buf[o - 1] == ' ') o--;
            date_buf[o] = '\0';
            return (o > 0) ? 1 : 0;
        }
        if (p[0] == '\r' && p[1] == '\n' && p[2] == '\r' && p[3] == '\n') break;
        p++;
    }
    return 0;
}

int http_fetch_live_date_and_place_ex(const char *date_host, const char *date_path,
                                      const char *place_host, const char *place_path,
                                      const char *user_agent, int port,
                                      char *date_buf, int date_max,
                                      char *place_buf, int place_max) {
    int got_any = 0;
    const char *d_host = (date_host && date_host[0] != '\0') ? date_host : HTTP_DEFAULT_DATE_HOST;
    const char *d_path = (date_path && date_path[0] != '\0') ? date_path : HTTP_DEFAULT_DATE_PATH;
    const char *p_host = (place_host && place_host[0] != '\0') ? place_host : HTTP_DEFAULT_PLACE_HOST;
    const char *p_path = (place_path && place_path[0] != '\0') ? place_path : HTTP_DEFAULT_PLACE_PATH;

    if (date_buf && date_max > 1) {
        date_buf[0] = '\0';
        char raw[HTTP_RAW_BUF_BYTES];
        int total = http_fetch_raw(d_host, port, d_path, user_agent, raw, (int)sizeof(raw));
        if (total > 0 && extract_http_date_header(raw, date_buf, date_max)) {
            got_any = 1;
            terminal_print("[HTTP] Live Date: ");
            terminal_print(date_buf);
            terminal_print("\n");
        }
    }

    if (place_buf && place_max > 1) {
        place_buf[0] = '\0';
        char raw[HTTP_RAW_BUF_BYTES];
        int total = http_fetch_raw(p_host, port, p_path, user_agent, raw, (int)sizeof(raw));
        if (total > 0) {
            const char *body = find_http_body(raw, total);
            char city[48];
            char country[48];
            int ci = 0, co = 0;
            const char *bp = body;
            while (*bp != '\0' && *bp != '\r' && *bp != '\n' && ci < (int)sizeof(city) - 1) {
                unsigned char ch = (unsigned char)*bp++;
                if (ch >= 0x20U && ch <= 0x7EU) city[ci++] = (char)ch;
            }
            city[ci] = '\0';
            while (*bp == '\r' || *bp == '\n') bp++;
            while (*bp != '\0' && *bp != '\r' && *bp != '\n' && co < (int)sizeof(country) - 1) {
                unsigned char ch = (unsigned char)*bp++;
                if (ch >= 0x20U && ch <= 0x7EU) country[co++] = (char)ch;
            }
            country[co] = '\0';

            int po = 0;
            for (int i = 0; city[i] && po < place_max - 1; i++) place_buf[po++] = city[i];
            if (ci > 0 && co > 0 && po + 2 < place_max) {
                place_buf[po++] = ',';
                place_buf[po++] = ' ';
            }
            for (int i = 0; country[i] && po < place_max - 1; i++) place_buf[po++] = country[i];
            place_buf[po] = '\0';

            if (po > 0) {
                got_any = 1;
                terminal_print("[HTTP] Live Place: ");
                terminal_print(place_buf);
                terminal_print("\n");
            }
        }
    }

    return got_any ? 0 : -1;
}

int http_fetch_live_date_and_place(char *date_buf, int date_max, char *place_buf, int place_max) {
    return http_fetch_live_date_and_place_ex(
        HTTP_DEFAULT_DATE_HOST, HTTP_DEFAULT_DATE_PATH,
        HTTP_DEFAULT_PLACE_HOST, HTTP_DEFAULT_PLACE_PATH,
        HTTP_DEFAULT_USER_AGENT, HTTP_DEFAULT_PORT,
        date_buf, date_max, place_buf, place_max
    );
}
