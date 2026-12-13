#include <stdint.h>
#include "../include/socket.h"
#include "../include/net.h"
#include "../include/terminal.h"

#define RX_BUF_CAP          2048
#define MAX_SOCKETS         16
#define TCP_EPHEMERAL_START 40000U
#define TCP_EPHEMERAL_END   60000U
#define TCP_ISN_BASE        10000U
#define TCP_ISN_STEP        1000U
#define TCP_TX_CHUNK_MAX    1024
#define TCP_WINDOW_BYTES    8192U
#define TCP_CONNECT_SPINS   1000000
#define TCP_RECV_SPINS      250000

#define TCP_FLAG_FIN        0x01U
#define TCP_FLAG_SYN        0x02U
#define TCP_FLAG_RST        0x04U
#define TCP_FLAG_ACK        0x10U
#define TCP_FLAG_PSH        0x08U
#define TCP_FLAG_SYN_ACK    (TCP_FLAG_SYN | TCP_FLAG_ACK)
#define TCP_FLAG_PSH_ACK    (TCP_FLAG_PSH | TCP_FLAG_ACK)
#define TCP_FLAG_FIN_ACK    (TCP_FLAG_FIN | TCP_FLAG_ACK)

enum tcp_state {
    TCP_CLOSED = 0,
    TCP_SYN_SENT,
    TCP_ESTABLISHED,
    TCP_FIN_WAIT
};

struct socket_descriptor {
    int active;
    enum tcp_state state;
    int domain;
    int type;
    int protocol;
    uint32_t remote_ip;
    uint16_t remote_port_be;
    uint16_t local_port_be;
    uint32_t seq_num;
    uint32_t ack_num;
    uint8_t rx_buf[RX_BUF_CAP];
    int rx_head;
    int rx_tail;
    int rx_count;
};

static struct socket_descriptor socket_table[MAX_SOCKETS];
static uint16_t next_ephemeral_port = (uint16_t)TCP_EPHEMERAL_START;

extern void net_send_ipv4_tcp(uint32_t dst_ip_host, uint16_t src_port_be, uint16_t dst_port_be,
                              uint32_t seq, uint32_t ack, uint8_t flags,
                              const uint8_t *payload, int payload_len);

static uint16_t hton16(uint16_t v) {
    return (uint16_t)((v >> 8) | (v << 8));
}

static uint32_t ntoh32(uint32_t v) {
    return ((v & 0x000000FFU) << 24) |
           ((v & 0x0000FF00U) << 8)  |
           ((v & 0x00FF0000U) >> 8)  |
           ((v & 0xFF000000U) >> 24);
}

static uint16_t alloc_ephemeral_port(void) {
    uint16_t port = next_ephemeral_port++;
    if (next_ephemeral_port > (uint16_t)TCP_EPHEMERAL_END) {
        next_ephemeral_port = (uint16_t)TCP_EPHEMERAL_START;
    }
    return port;
}

static void rx_push(struct socket_descriptor *s, const uint8_t *data, int len) {
    for (int i = 0; i < len; i++) {
        if (s->rx_count >= RX_BUF_CAP) break;
        s->rx_buf[s->rx_head] = data[i];
        s->rx_head = (s->rx_head + 1) % RX_BUF_CAP;
        s->rx_count++;
    }
}

static int rx_pop(struct socket_descriptor *s, uint8_t *out, int max_len) {
    int n = 0;
    while (n < max_len && s->rx_count > 0) {
        out[n++] = s->rx_buf[s->rx_tail];
        s->rx_tail = (s->rx_tail + 1) % RX_BUF_CAP;
        s->rx_count--;
    }
    return n;
}

void socket_on_tcp_segment(uint32_t src_ip, uint16_t src_port_be, uint16_t dst_port_be,
                           const uint8_t *tcp_seg, int tcp_len) {
    if (tcp_len < 20) return;
    uint32_t seg_seq = ntoh32(*(const uint32_t *)(tcp_seg + 4));
    uint32_t seg_ack = ntoh32(*(const uint32_t *)(tcp_seg + 8));
    int doff = ((tcp_seg[12] >> 4) & 0x0F) * 4;
    if (doff < 20 || doff > tcp_len) return;
    uint8_t flags = tcp_seg[13];
    const uint8_t *payload = tcp_seg + doff;
    int payload_len = tcp_len - doff;

    for (int i = 0; i < MAX_SOCKETS; i++) {
        struct socket_descriptor *s = &socket_table[i];
        if (!s->active) continue;
        if (s->remote_ip == src_ip && s->remote_port_be == src_port_be && s->local_port_be == dst_port_be) {
            if (flags & TCP_FLAG_RST) {
                s->state = TCP_CLOSED;
                return;
            }
            if (s->state == TCP_SYN_SENT && (flags & TCP_FLAG_SYN_ACK) == TCP_FLAG_SYN_ACK) {
                terminal_print("[TCP] SYN-ACK received, connection established.\n");
                s->ack_num = seg_seq + 1U;
                s->seq_num = seg_ack;
                s->state = TCP_ESTABLISHED;
                net_send_ipv4_tcp(s->remote_ip, s->local_port_be, s->remote_port_be,
                                  s->seq_num, s->ack_num, TCP_FLAG_ACK, 0, 0);
            } else if (s->state == TCP_ESTABLISHED || s->state == TCP_FIN_WAIT) {
                if (payload_len > 0) {
                    if (s->ack_num == 0 || seg_seq == s->ack_num) {
                        rx_push(s, payload, payload_len);
                        s->ack_num = seg_seq + (uint32_t)payload_len;
                    }
                    net_send_ipv4_tcp(s->remote_ip, s->local_port_be, s->remote_port_be,
                                      s->seq_num, s->ack_num, TCP_FLAG_ACK, 0, 0);
                }
                if (flags & TCP_FLAG_FIN) {
                    s->ack_num += 1U;
                    net_send_ipv4_tcp(s->remote_ip, s->local_port_be, s->remote_port_be,
                                      s->seq_num, s->ack_num, TCP_FLAG_FIN_ACK, 0, 0);
                    s->state = TCP_CLOSED;
                }
            }
            return;
        }
    }
}

void socket_subsystem_init(void) {
    for (int i = 0; i < MAX_SOCKETS; i++) {
        socket_table[i].active = 0;
        socket_table[i].state = TCP_CLOSED;
        socket_table[i].rx_head = 0;
        socket_table[i].rx_tail = 0;
        socket_table[i].rx_count = 0;
    }
    terminal_print("[Socket] TCP socket subsystem initialized.\n");
}

int socket_create(int domain, int type, int protocol) {
    for (int i = 0; i < MAX_SOCKETS; i++) {
        if (!socket_table[i].active) {
            socket_table[i].active = 1;
            socket_table[i].state = TCP_CLOSED;
            socket_table[i].domain = domain;
            socket_table[i].type = type;
            socket_table[i].protocol = protocol;
            socket_table[i].local_port_be = hton16(alloc_ephemeral_port());
            socket_table[i].seq_num = TCP_ISN_BASE + (uint32_t)(i * (int)TCP_ISN_STEP);
            socket_table[i].ack_num = 0;
            socket_table[i].rx_head = 0;
            socket_table[i].rx_tail = 0;
            socket_table[i].rx_count = 0;
            return i;
        }
    }
    return -1;
}

int socket_connect(int sockfd, const struct sockaddr_in *addr, int addrlen) {
    (void)addrlen;
    if (!addr || sockfd < 0 || sockfd >= MAX_SOCKETS || !socket_table[sockfd].active) {
        return -1;
    }

    struct socket_descriptor *s = &socket_table[sockfd];
    s->remote_ip = addr->sin_addr;
    s->remote_port_be = addr->sin_port;
    s->state = TCP_SYN_SENT;

    net_send_ipv4_tcp(s->remote_ip, s->local_port_be, s->remote_port_be,
                      s->seq_num, 0, TCP_FLAG_SYN, 0, 0);
    s->seq_num += 1U;

    for (int spin = 0; spin < TCP_CONNECT_SPINS; spin++) {
        net_poll();
        if (s->state == TCP_ESTABLISHED || s->state == TCP_CLOSED) break;
    }

    return (s->state == TCP_ESTABLISHED) ? 0 : -1;
}

int socket_send(int sockfd, const void *buf, int len, int flags) {
    (void)flags;
    if (!buf || len <= 0 || sockfd < 0 || sockfd >= MAX_SOCKETS || !socket_table[sockfd].active) {
        return -1;
    }

    struct socket_descriptor *s = &socket_table[sockfd];
    if (s->state != TCP_ESTABLISHED) return -1;

    int sent = 0;
    const uint8_t *p = (const uint8_t *)buf;
    while (sent < len) {
        int chunk = len - sent;
        if (chunk > TCP_TX_CHUNK_MAX) chunk = TCP_TX_CHUNK_MAX;
        net_send_ipv4_tcp(s->remote_ip, s->local_port_be, s->remote_port_be,
                          s->seq_num, s->ack_num, TCP_FLAG_PSH_ACK, p + sent, chunk);
        s->seq_num += (uint32_t)chunk;
        sent += chunk;
    }
    return sent;
}

int socket_recv(int sockfd, void *buf, int len, int flags) {
    (void)flags;
    if (!buf || len <= 0 || sockfd < 0 || sockfd >= MAX_SOCKETS || !socket_table[sockfd].active) {
        return -1;
    }

    struct socket_descriptor *s = &socket_table[sockfd];
    for (int spin = 0; spin < TCP_RECV_SPINS; spin++) {
        net_poll();
        if (s->rx_count > 0 || s->state == TCP_CLOSED) break;
    }

    return rx_pop(s, (uint8_t *)buf, len);
}

void socket_close(int sockfd) {
    if (sockfd >= 0 && sockfd < MAX_SOCKETS && socket_table[sockfd].active) {
        struct socket_descriptor *s = &socket_table[sockfd];
        if (s->state == TCP_ESTABLISHED || s->state == TCP_SYN_SENT) {
            net_send_ipv4_tcp(s->remote_ip, s->local_port_be, s->remote_port_be,
                              s->seq_num, s->ack_num, TCP_FLAG_FIN_ACK, 0, 0);
        }
        s->state = TCP_CLOSED;
        s->active = 0;
    }
}
