#include <stddef.h>
#include <stdint.h>
#include <stdint.h>
#include "../include/net.h"
#include "../include/terminal.h"

#define ETH_ALEN           6
#define ETH_FRAME_MAX      1514
#define ETH_UDP_FRAME_MAX  1500
#define ETH_P_ARP          0x0806U
#define ETH_P_IP           0x0800U

#define ARP_HTYPE_ETH      1U
#define ARP_OP_REQUEST     1U
#define ARP_OP_REPLY       2U

#define IP_VERSION_4       4U
#define IP_IHL_WORDS       5U
#define IP_DEFAULT_TTL     64U
#define IP_BROADCAST_HOST  0xFFFFFFFFU

#define IPPROTO_ICMP       1U
#define IPPROTO_TCP        6U
#define IPPROTO_UDP        17U

#define ICMP_ECHO_REQUEST  8U
#define ICMP_ECHO_REPLY    0U

#define UDP_MAX_PAYLOAD    512
#define UDP_PORT_BOOTPS    67U
#define UDP_PORT_BOOTPC    68U
#define UDP_PORT_DNS       53U

#define DHCP_OP_REQUEST    1U
#define DHCP_OP_REPLY      2U
#define DHCP_HTYPE_ETH     1U
#define DHCP_HLEN_ETH      6U
#define DHCP_MAGIC_COOKIE  0x63825363U
#define DHCP_MSG_DISCOVER  1U
#define DHCP_MSG_OFFER     2U
#define DHCP_MSG_REQUEST   3U
#define DHCP_MSG_ACK       5U
#define DHCP_OPT_PAD       0U
#define DHCP_OPT_SUBNET    1U
#define DHCP_OPT_ROUTER    3U
#define DHCP_OPT_DNS       6U
#define DHCP_OPT_REQ_IP    50U
#define DHCP_OPT_MSG_TYPE  53U
#define DHCP_OPT_SERVER_ID 54U
#define DHCP_OPT_END       255U

#define DNS_MAX_PKT_BYTES  256
#define DNS_TXID_BASE      0x4E00U
#define DNS_FLAG_RD        0x0100U
#define DNS_FLAG_QR        0x8000U
#define DNS_QTYPE_A        1U
#define DNS_QCLASS_IN      1U

#define ARP_CACHE_SIZE     16
#define ARP_POLL_SPINS     200000
#define DNS_POLL_SPINS     2000000
#define DHCP_POLL_SPINS    1500000

struct eth_hdr {
    uint8_t dst[ETH_ALEN];
    uint8_t src[ETH_ALEN];
    uint16_t ethertype;
} __attribute__((packed));

struct arp_pkt {
    uint16_t htype;
    uint16_t ptype;
    uint8_t hlen;
    uint8_t plen;
    uint16_t oper;
    uint8_t sha[ETH_ALEN];
    uint32_t spa;
    uint8_t tha[ETH_ALEN];
    uint32_t tpa;
} __attribute__((packed));

struct ipv4_hdr {
    uint8_t ihl_version;
    uint8_t tos;
    uint16_t total_len;
    uint16_t id;
    uint16_t frag_off;
    uint8_t ttl;
    uint8_t protocol;
    uint16_t checksum;
    uint32_t src_ip;
    uint32_t dst_ip;
} __attribute__((packed));

struct icmp_hdr {
    uint8_t type;
    uint8_t code;
    uint16_t checksum;
    uint16_t id;
    uint16_t seq;
} __attribute__((packed));

struct dhcp_pkt {
    uint8_t op;
    uint8_t htype;
    uint8_t hlen;
    uint8_t hops;
    uint32_t xid;
    uint16_t secs;
    uint16_t flags;
    uint32_t ciaddr;
    uint32_t yiaddr;
    uint32_t siaddr;
    uint32_t giaddr;
    uint8_t chaddr[16];
    uint8_t sname[64];
    uint8_t file[128];
    uint32_t magic;
    uint8_t options[312];
} __attribute__((packed));

struct arp_entry {
    int valid;
    uint32_t ip_host;
    uint8_t mac[ETH_ALEN];
};

static struct arp_entry arp_cache[ARP_CACHE_SIZE];
static uint8_t local_mac[ETH_ALEN] = {0, 0, 0, 0, 0, 0};
static uint32_t local_ip = NET_DEFAULT_LOCAL_IP;
static uint32_t local_netmask = NET_DEFAULT_NETMASK;
static uint32_t gateway_ip = NET_DEFAULT_GATEWAY;
static uint32_t dns_server_ip = NET_DEFAULT_DNS_IP;
static uint16_t dns_server_port = NET_DEFAULT_DNS_PORT;
static uint16_t dns_client_port = NET_DEFAULT_DNS_SPORT;
static uint16_t ip_ident_counter = 1;

static volatile int dns_reply_ready = 0;
static volatile uint16_t dns_expected_id = 0;
static volatile uint32_t dns_resolved_ip_host = 0;

static volatile int dhcp_offer_ready = 0;
static volatile int dhcp_ack_ready = 0;
static volatile uint32_t dhcp_xid_active = 0;
static volatile uint32_t dhcp_offered_ip = 0;
static volatile uint32_t dhcp_server_ip = 0;
static volatile uint32_t dhcp_offered_mask = 0;
static volatile uint32_t dhcp_offered_gw = 0;
static volatile uint32_t dhcp_offered_dns = 0;

extern void virtio_net_driver_init(void);
extern void virtio_net_poll(void);
extern void virtio_net_send_packet(void *packet_data, int length);
extern void virtio_net_get_mac(uint8_t out_mac[6]);
extern void socket_on_tcp_segment(uint32_t src_ip, uint16_t src_port_be, uint16_t dst_port_be,
                                   const uint8_t *tcp_seg, int tcp_len);
extern void net_send_ipv4_tcp(uint32_t dst_ip_host, uint16_t src_port_be, uint16_t dst_port_be,
                              uint32_t seq, uint32_t ack, uint8_t flags,
                              const uint8_t *payload, int payload_len);

static uint16_t bswap16(uint16_t v) {
    return (uint16_t)((v >> 8) | (v << 8));
}

static uint32_t bswap32(uint32_t v) {
    return ((v & 0x000000FFU) << 24) |
           ((v & 0x0000FF00U) << 8)  |
           ((v & 0x00FF0000U) >> 8)  |
           ((v & 0xFF000000U) >> 24);
}

void net_set_ipv4_config(uint32_t local_ip_host, uint32_t netmask_host, uint32_t gateway_ip_host) {
    local_ip = local_ip_host;
    if (netmask_host != 0U) local_netmask = netmask_host;
    gateway_ip = gateway_ip_host;
}

void net_get_ipv4_config(uint32_t *out_local_ip_host, uint32_t *out_netmask_host, uint32_t *out_gateway_ip_host) {
    if (out_local_ip_host) *out_local_ip_host = local_ip;
    if (out_netmask_host) *out_netmask_host = local_netmask;
    if (out_gateway_ip_host) *out_gateway_ip_host = gateway_ip;
}

void net_set_dns_server(uint32_t dns_ip_host, uint16_t dns_port_host) {
    if (dns_ip_host != 0U) dns_server_ip = dns_ip_host;
    if (dns_port_host != 0U) dns_server_port = dns_port_host;
}

void net_get_dns_server(uint32_t *out_dns_ip_host, uint16_t *out_dns_port_host) {
    if (out_dns_ip_host) *out_dns_ip_host = dns_server_ip;
    if (out_dns_port_host) *out_dns_port_host = dns_server_port;
}

static uint32_t sum16_partial(const void *data, int len) {
    uint32_t sum = 0;
    const uint8_t *b = (const uint8_t *)data;
    int i = 0;
    while (i + 1 < len) {
        uint16_t word = (uint16_t)(((uint16_t)b[i] << 8) | (uint16_t)b[i + 1]);
        sum += word;
        i += 2;
    }
    if (i < len) {
        sum += (uint16_t)((uint16_t)b[i] << 8);
    }
    return sum;
}

static uint16_t net_checksum16(const void *data, int len) {
    uint32_t sum = sum16_partial(data, len);
    while (sum >> 16) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }
    return bswap16((uint16_t)(~sum));
}

static uint16_t tcp_checksum16(uint32_t src_ip_host, uint32_t dst_ip_host,
                               const uint8_t *tcp_seg, uint16_t tcp_len) {
    struct {
        uint32_t src_be;
        uint32_t dst_be;
        uint8_t zero;
        uint8_t proto;
        uint16_t tcp_len_be;
    } __attribute__((packed)) phdr;

    phdr.src_be = bswap32(src_ip_host);
    phdr.dst_be = bswap32(dst_ip_host);
    phdr.zero = 0;
    phdr.proto = IPPROTO_TCP;
    phdr.tcp_len_be = bswap16(tcp_len);

    uint32_t sum = sum16_partial(&phdr, (int)sizeof(phdr)) +
                   sum16_partial(tcp_seg, (int)tcp_len);
    while (sum >> 16) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }
    return bswap16((uint16_t)(~sum));
}

static uint16_t udp_checksum16(uint32_t src_ip_host, uint32_t dst_ip_host,
                               const uint8_t *udp_seg, uint16_t udp_len) {
    struct {
        uint32_t src_be;
        uint32_t dst_be;
        uint8_t zero;
        uint8_t proto;
        uint16_t udp_len_be;
    } __attribute__((packed)) phdr;

    phdr.src_be = bswap32(src_ip_host);
    phdr.dst_be = bswap32(dst_ip_host);
    phdr.zero = 0;
    phdr.proto = IPPROTO_UDP;
    phdr.udp_len_be = bswap16(udp_len);

    uint32_t sum = sum16_partial(&phdr, (int)sizeof(phdr)) +
                   sum16_partial(udp_seg, (int)udp_len);
    while (sum >> 16) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }
    uint16_t csum = bswap16((uint16_t)(~sum));
    return (csum == 0) ? 0xFFFFU : csum;
}

static void arp_update(uint32_t ip_host, const uint8_t mac[ETH_ALEN]) {
    if (ip_host == 0U || !mac) return;
    for (int i = 0; i < ARP_CACHE_SIZE; i++) {
        if (arp_cache[i].valid && arp_cache[i].ip_host == ip_host) {
            for (int j = 0; j < ETH_ALEN; j++) arp_cache[i].mac[j] = mac[j];
            return;
        }
    }
    for (int i = 0; i < ARP_CACHE_SIZE; i++) {
        if (!arp_cache[i].valid) {
            arp_cache[i].valid = 1;
            arp_cache[i].ip_host = ip_host;
            for (int j = 0; j < ETH_ALEN; j++) arp_cache[i].mac[j] = mac[j];
            return;
        }
    }
    arp_cache[0].valid = 1;
    arp_cache[0].ip_host = ip_host;
    for (int j = 0; j < ETH_ALEN; j++) arp_cache[0].mac[j] = mac[j];
}

static int arp_lookup(uint32_t ip_host, uint8_t out_mac[ETH_ALEN]) {
    for (int i = 0; i < ARP_CACHE_SIZE; i++) {
        if (arp_cache[i].valid && arp_cache[i].ip_host == ip_host) {
            for (int j = 0; j < ETH_ALEN; j++) out_mac[j] = arp_cache[i].mac[j];
            return 1;
        }
    }
    return 0;
}

static uint32_t select_next_hop(uint32_t dst_ip_host) {
    if (dst_ip_host == IP_BROADCAST_HOST) return IP_BROADCAST_HOST;
    if (local_netmask != 0U && (dst_ip_host & local_netmask) == (local_ip & local_netmask)) {
        return dst_ip_host;
    }
    return (gateway_ip != 0U) ? gateway_ip : dst_ip_host;
}

void send_arp_request(unsigned int target_ip) {
    uint32_t target_ip_host = (uint32_t)target_ip;
    uint8_t frame[sizeof(struct eth_hdr) + sizeof(struct arp_pkt)];
    struct eth_hdr *eth = (struct eth_hdr *)frame;
    struct arp_pkt *arp = (struct arp_pkt *)(frame + sizeof(struct eth_hdr));

    for (int i = 0; i < ETH_ALEN; i++) {
        eth->dst[i] = 0xFFU;
        eth->src[i] = local_mac[i];
        arp->sha[i] = local_mac[i];
        arp->tha[i] = 0x00U;
    }
    eth->ethertype = bswap16(ETH_P_ARP);

    arp->htype = bswap16(ARP_HTYPE_ETH);
    arp->ptype = bswap16(ETH_P_IP);
    arp->hlen = ETH_ALEN;
    arp->plen = 4;
    arp->oper = bswap16(ARP_OP_REQUEST);
    arp->spa = bswap32(local_ip);
    arp->tpa = bswap32(target_ip_host);

    virtio_net_send_packet(frame, (int)sizeof(frame));
}

static int net_send_ipv4_udp_from(uint32_t src_ip_host, uint32_t dst_ip_host,
                                  uint16_t src_port_host, uint16_t dst_port_host,
                                  const uint8_t *payload, int payload_len) {
    if (payload_len < 0) payload_len = 0;
    if (payload_len > UDP_MAX_PAYLOAD) return -1;

    uint32_t next_hop = select_next_hop(dst_ip_host);
    uint8_t dst_mac[ETH_ALEN];
    if (next_hop == IP_BROADCAST_HOST) {
        for (int i = 0; i < ETH_ALEN; i++) dst_mac[i] = 0xFFU;
    } else if (!arp_lookup(next_hop, dst_mac)) {
        send_arp_request(next_hop);
        for (int i = 0; i < ARP_POLL_SPINS; i++) {
            virtio_net_poll();
            if (arp_lookup(next_hop, dst_mac)) break;
        }
        if (!arp_lookup(next_hop, dst_mac)) return -1;
    }

    uint8_t frame[ETH_UDP_FRAME_MAX];
    struct eth_hdr *eth = (struct eth_hdr *)frame;
    for (int i = 0; i < ETH_ALEN; i++) {
        eth->dst[i] = dst_mac[i];
        eth->src[i] = local_mac[i];
    }
    eth->ethertype = bswap16(ETH_P_IP);

    uint16_t udp_len = (uint16_t)(8 + payload_len);
    uint16_t ip_total = (uint16_t)(sizeof(struct ipv4_hdr) + udp_len);
    if (sizeof(struct eth_hdr) + ip_total > sizeof(frame)) return -1;

    struct ipv4_hdr *ip = (struct ipv4_hdr *)(frame + sizeof(struct eth_hdr));
    ip->ihl_version = (uint8_t)((IP_VERSION_4 << 4) | IP_IHL_WORDS);
    ip->tos = 0;
    ip->total_len = bswap16(ip_total);
    ip->id = bswap16(ip_ident_counter++);
    ip->frag_off = 0;
    ip->ttl = IP_DEFAULT_TTL;
    ip->protocol = IPPROTO_UDP;
    ip->checksum = 0;
    ip->src_ip = bswap32(src_ip_host);
    ip->dst_ip = bswap32(dst_ip_host);
    ip->checksum = net_checksum16(ip, (int)sizeof(struct ipv4_hdr));

    uint8_t *udp = frame + sizeof(struct eth_hdr) + sizeof(struct ipv4_hdr);
    *(uint16_t *)(udp + 0) = bswap16(src_port_host);
    *(uint16_t *)(udp + 2) = bswap16(dst_port_host);
    *(uint16_t *)(udp + 4) = bswap16(udp_len);
    *(uint16_t *)(udp + 6) = 0;
    for (int i = 0; i < payload_len; i++) {
        udp[8 + i] = payload[i];
    }
    *(uint16_t *)(udp + 6) = udp_checksum16(src_ip_host, dst_ip_host, udp, udp_len);

    virtio_net_send_packet(frame, (int)(sizeof(struct eth_hdr) + ip_total));
    return payload_len;
}

int net_send_ipv4_udp(uint32_t dst_ip_host, uint16_t src_port_host, uint16_t dst_port_host,
                      const uint8_t *payload, int payload_len) {
    return net_send_ipv4_udp_from(local_ip, dst_ip_host, src_port_host, dst_port_host,
                                  payload, payload_len);
}

static void dhcp_on_udp_packet(uint16_t src_port_be, uint16_t dst_port_be,
                               const uint8_t *data, int len) {
    if (bswap16(src_port_be) != UDP_PORT_BOOTPS || bswap16(dst_port_be) != UDP_PORT_BOOTPC) return;
    if (len < (int)(sizeof(struct dhcp_pkt) - sizeof(((struct dhcp_pkt *)0)->options) + 4)) return;

    const struct dhcp_pkt *pkt = (const struct dhcp_pkt *)data;
    if (pkt->op != DHCP_OP_REPLY) return;
    if (bswap32(pkt->xid) != dhcp_xid_active) return;
    if (bswap32(pkt->magic) != DHCP_MAGIC_COOKIE) return;

    uint8_t msg_type = 0;
    uint32_t mask = 0;
    uint32_t gw = 0;
    uint32_t dns = 0;
    uint32_t srv_id = bswap32(pkt->siaddr);

    int opt_bytes = len - (int)(sizeof(struct dhcp_pkt) - sizeof(pkt->options));
    int idx = 0;
    while (idx < opt_bytes) {
        uint8_t code = pkt->options[idx++];
        if (code == DHCP_OPT_PAD) continue;
        if (code == DHCP_OPT_END) break;
        if (idx >= opt_bytes) break;
        uint8_t olen = pkt->options[idx++];
        if (idx + (int)olen > opt_bytes) break;

        const uint8_t *oval = &pkt->options[idx];
        if (code == DHCP_OPT_MSG_TYPE && olen >= 1) {
            msg_type = oval[0];
        } else if (code == DHCP_OPT_SUBNET && olen >= 4) {
            mask = ((uint32_t)oval[0] << 24) | ((uint32_t)oval[1] << 16) |
                   ((uint32_t)oval[2] << 8)  | ((uint32_t)oval[3]);
        } else if (code == DHCP_OPT_ROUTER && olen >= 4) {
            gw = ((uint32_t)oval[0] << 24) | ((uint32_t)oval[1] << 16) |
                 ((uint32_t)oval[2] << 8)  | ((uint32_t)oval[3]);
        } else if (code == DHCP_OPT_DNS && olen >= 4) {
            dns = ((uint32_t)oval[0] << 24) | ((uint32_t)oval[1] << 16) |
                  ((uint32_t)oval[2] << 8)  | ((uint32_t)oval[3]);
        } else if (code == DHCP_OPT_SERVER_ID && olen >= 4) {
            srv_id = ((uint32_t)oval[0] << 24) | ((uint32_t)oval[1] << 16) |
                     ((uint32_t)oval[2] << 8)  | ((uint32_t)oval[3]);
        }
        idx += (int)olen;
    }

    if (msg_type == DHCP_MSG_OFFER && bswap32(pkt->yiaddr) != 0U) {
        dhcp_offered_ip = bswap32(pkt->yiaddr);
        dhcp_server_ip = srv_id;
        dhcp_offered_mask = mask;
        dhcp_offered_gw = gw;
        dhcp_offered_dns = dns;
        dhcp_offer_ready = 1;
    } else if (msg_type == DHCP_MSG_ACK && bswap32(pkt->yiaddr) != 0U) {
        dhcp_offered_ip = bswap32(pkt->yiaddr);
        if (srv_id != 0U) dhcp_server_ip = srv_id;
        if (mask != 0U) dhcp_offered_mask = mask;
        if (gw != 0U) dhcp_offered_gw = gw;
        if (dns != 0U) dhcp_offered_dns = dns;
        dhcp_ack_ready = 1;
    }
}

static int send_dhcp_message(uint8_t msg_type, uint32_t xid, uint32_t req_ip, uint32_t srv_ip) {
    struct dhcp_pkt pkt;
    uint8_t *raw = (uint8_t *)&pkt;
    for (unsigned int i = 0; i < sizeof(pkt); i++) raw[i] = 0;

    pkt.op = DHCP_OP_REQUEST;
    pkt.htype = DHCP_HTYPE_ETH;
    pkt.hlen = DHCP_HLEN_ETH;
    pkt.hops = 0;
    pkt.xid = bswap32(xid);
    pkt.flags = bswap16(0x8000U);
    for (int i = 0; i < ETH_ALEN; i++) pkt.chaddr[i] = local_mac[i];
    pkt.magic = bswap32(DHCP_MAGIC_COOKIE);

    int o = 0;
    pkt.options[o++] = (uint8_t)DHCP_OPT_MSG_TYPE;
    pkt.options[o++] = 1U;
    pkt.options[o++] = msg_type;

    if (msg_type == DHCP_MSG_REQUEST && req_ip != 0U) {
        pkt.options[o++] = (uint8_t)DHCP_OPT_REQ_IP;
        pkt.options[o++] = 4U;
        pkt.options[o++] = (uint8_t)((req_ip >> 24) & 0xFFU);
        pkt.options[o++] = (uint8_t)((req_ip >> 16) & 0xFFU);
        pkt.options[o++] = (uint8_t)((req_ip >> 8) & 0xFFU);
        pkt.options[o++] = (uint8_t)(req_ip & 0xFFU);

        if (srv_ip != 0U) {
            pkt.options[o++] = (uint8_t)DHCP_OPT_SERVER_ID;
            pkt.options[o++] = 4U;
            pkt.options[o++] = (uint8_t)((srv_ip >> 24) & 0xFFU);
            pkt.options[o++] = (uint8_t)((srv_ip >> 16) & 0xFFU);
            pkt.options[o++] = (uint8_t)((srv_ip >> 8) & 0xFFU);
            pkt.options[o++] = (uint8_t)(srv_ip & 0xFFU);
        }
    }

    pkt.options[o++] = (uint8_t)DHCP_OPT_END;
    int wire_len = (int)(sizeof(pkt) - sizeof(pkt.options)) + o;
    return net_send_ipv4_udp_from(0U, IP_BROADCAST_HOST, UDP_PORT_BOOTPC, UDP_PORT_BOOTPS,
                                  raw, wire_len);
}

int net_dhcp_configure(void) {
    uint32_t xid = 0x53545230U ^ (uint32_t)ip_ident_counter;
    dhcp_xid_active = xid;
    dhcp_offer_ready = 0;
    dhcp_ack_ready = 0;
    dhcp_offered_ip = 0;
    dhcp_server_ip = 0;
    dhcp_offered_mask = 0;
    dhcp_offered_gw = 0;
    dhcp_offered_dns = 0;

    if (send_dhcp_message(DHCP_MSG_DISCOVER, xid, 0U, 0U) < 0) return -1;

    for (int i = 0; i < DHCP_POLL_SPINS; i++) {
        virtio_net_poll();
        if (dhcp_offer_ready) break;
    }
    if (!dhcp_offer_ready || dhcp_offered_ip == 0U) return -1;

    if (send_dhcp_message(DHCP_MSG_REQUEST, xid, dhcp_offered_ip, dhcp_server_ip) < 0) return -1;

    for (int i = 0; i < DHCP_POLL_SPINS; i++) {
        virtio_net_poll();
        if (dhcp_ack_ready) break;
    }
    if (!dhcp_ack_ready || dhcp_offered_ip == 0U) return -1;

    local_ip = dhcp_offered_ip;
    if (dhcp_offered_mask != 0U) local_netmask = dhcp_offered_mask;
    if (dhcp_offered_gw != 0U) gateway_ip = dhcp_offered_gw;
    if (dhcp_offered_dns != 0U) dns_server_ip = dhcp_offered_dns;
    return 0;
}

void net_subsystem_init(void) {
    for (int i = 0; i < ARP_CACHE_SIZE; i++) {
        arp_cache[i].valid = 0;
    }
    local_ip = NET_DEFAULT_LOCAL_IP;
    local_netmask = NET_DEFAULT_NETMASK;
    gateway_ip = NET_DEFAULT_GATEWAY;
    dns_server_ip = NET_DEFAULT_DNS_IP;
    dns_server_port = NET_DEFAULT_DNS_PORT;

    virtio_net_driver_init();
    virtio_net_get_mac(local_mac);

    if (net_dhcp_configure() != 0) {
        send_arp_request(gateway_ip);
        terminal_print("[Net] Static IPv4/ARP/TCP fallback initialized.\n");
    } else {
        send_arp_request(gateway_ip);
        terminal_print("[Net] DHCP IPv4/ARP/TCP stack initialized.\n");
    }
}

static void dns_on_udp_packet(uint16_t src_port_be, const uint8_t *data, int len) {
    if (bswap16(src_port_be) != dns_server_port || len < 12) return;
    uint16_t id = (uint16_t)(((uint16_t)data[0] << 8) | (uint16_t)data[1]);
    uint16_t flags = (uint16_t)(((uint16_t)data[2] << 8) | (uint16_t)data[3]);
    uint16_t qdcount = (uint16_t)(((uint16_t)data[4] << 8) | (uint16_t)data[5]);
    uint16_t ancount = (uint16_t)(((uint16_t)data[6] << 8) | (uint16_t)data[7]);

    if (!dns_reply_ready && id == dns_expected_id && (flags & DNS_FLAG_QR) && ancount > 0) {
        int pos = 12;
        for (int q = 0; q < (int)qdcount && pos < len; q++) {
            while (pos < len && data[pos] != 0) {
                if ((data[pos] & 0xC0U) == 0xC0U) {
                    pos += 2;
                    goto q_done;
                }
                pos += 1 + (int)data[pos];
            }
            if (pos < len && data[pos] == 0) pos += 1;
q_done:
            pos += 4;
        }

        for (int a = 0; a < (int)ancount && pos + 10 <= len; a++) {
            if ((data[pos] & 0xC0U) == 0xC0U) {
                pos += 2;
            } else {
                while (pos < len && data[pos] != 0) {
                    if ((data[pos] & 0xC0U) == 0xC0U) {
                        if (pos + 2 > len) { pos = len; break; }
                        pos += 2;
                        goto name_done;
                    }
                    int llen = (int)data[pos];
                    if (llen <= 0 || pos + 1 + llen > len) { pos = len; break; }
                    pos += 1 + llen;
                }
                if (pos < len && data[pos] == 0) pos += 1;
            }
name_done:
            if (pos + 10 > len) break;
            uint16_t rtype = (uint16_t)(((uint16_t)data[pos] << 8) | (uint16_t)data[pos + 1]);
            uint16_t rclass = (uint16_t)(((uint16_t)data[pos + 2] << 8) | (uint16_t)data[pos + 3]);
            uint16_t rdlen = (uint16_t)(((uint16_t)data[pos + 8] << 8) | (uint16_t)data[pos + 9]);
            pos += 10;
            if (pos + (int)rdlen > len) break;
            if (rtype == DNS_QTYPE_A && rclass == DNS_QCLASS_IN && rdlen == 4U) {
                dns_resolved_ip_host =
                    ((uint32_t)data[pos] << 24) |
                    ((uint32_t)data[pos + 1] << 16) |
                    ((uint32_t)data[pos + 2] << 8) |
                    ((uint32_t)data[pos + 3]);
                dns_reply_ready = 1;
                return;
            }
            pos += (int)rdlen;
        }
    }
}

static int parse_ipv4_dotted(const char *s, uint32_t *out_ip) {
    if (!s || !out_ip) return 0;
    uint32_t parts[4] = {0, 0, 0, 0};
    int idx = 0, digits = 0;
    for (int i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            parts[idx] = parts[idx] * 10U + (uint32_t)(c - '0');
            if (parts[idx] > 255U) return 0;
            digits++;
        } else if (c == '.') {
            if (digits == 0 || idx >= 3) return 0;
            idx++;
            digits = 0;
        } else {
            return 0;
        }
    }
    if (idx != 3 || digits == 0) return 0;
    *out_ip = NET_IPV4_ADDR(parts[0], parts[1], parts[2], parts[3]);
    return 1;
}

int net_resolve_ipv4(const char *host, uint32_t *out_ip_host) {
    if (!host || !out_ip_host) return -1;
    if (parse_ipv4_dotted(host, out_ip_host)) return 0;

    uint8_t pkt[DNS_MAX_PKT_BYTES];
    uint16_t txid = (uint16_t)(DNS_TXID_BASE + (ip_ident_counter & 0x00FFU));
    pkt[0] = (uint8_t)(txid >> 8);
    pkt[1] = (uint8_t)(txid & 0xFFU);
    pkt[2] = (uint8_t)(DNS_FLAG_RD >> 8);
    pkt[3] = (uint8_t)(DNS_FLAG_RD & 0xFFU);
    pkt[4] = 0x00; pkt[5] = 0x01;
    pkt[6] = 0x00; pkt[7] = 0x00;
    pkt[8] = 0x00; pkt[9] = 0x00;
    pkt[10] = 0x00; pkt[11] = 0x00;

    int pos = 12;
    const char *p = host;
    while (*p != '\0') {
        const char *dot = p;
        while (*dot != '\0' && *dot != '.') dot++;
        int label_len = (int)(dot - p);
        if (label_len <= 0 || label_len > 63 || pos + 1 + label_len >= (int)sizeof(pkt) - 5) return -1;
        pkt[pos++] = (uint8_t)label_len;
        for (int k = 0; k < label_len; k++) pkt[pos++] = (uint8_t)p[k];
        if (*dot == '.') p = dot + 1;
        else break;
    }
    pkt[pos++] = 0x00;
    pkt[pos++] = (uint8_t)(DNS_QTYPE_A >> 8);
    pkt[pos++] = (uint8_t)(DNS_QTYPE_A & 0xFFU);
    pkt[pos++] = (uint8_t)(DNS_QCLASS_IN >> 8);
    pkt[pos++] = (uint8_t)(DNS_QCLASS_IN & 0xFFU);

    dns_reply_ready = 0;
    dns_expected_id = txid;
    dns_resolved_ip_host = 0;

    uint16_t sport = dns_client_port++;
    if (dns_client_port < 49152U) dns_client_port = 49152U;

    if (net_send_ipv4_udp(dns_server_ip, sport, dns_server_port, pkt, pos) < 0) {
        return -1;
    }

    for (int spin = 0; spin < DNS_POLL_SPINS; spin++) {
        virtio_net_poll();
        if (dns_reply_ready) {
            *out_ip_host = dns_resolved_ip_host;
            return 0;
        }
    }
    return -1;
}

static volatile unsigned int icmp_echo_replies = 0;

unsigned int net_get_icmp_echo_replies(void) {
    return icmp_echo_replies;
}

int net_send_icmp_echo(uint32_t dst_ip_host, uint8_t ttl, uint16_t ident, uint16_t seq) {
    uint32_t next_hop = select_next_hop(dst_ip_host);
    uint8_t dst_mac[ETH_ALEN];
    if (next_hop == IP_BROADCAST_HOST) {
        for (int i = 0; i < ETH_ALEN; i++) dst_mac[i] = 0xFFU;
    } else if (!arp_lookup(next_hop, dst_mac)) {
        send_arp_request(next_hop);
        for (int i = 0; i < ARP_POLL_SPINS; i++) {
            virtio_net_poll();
            if (arp_lookup(next_hop, dst_mac)) break;
        }
        if (!arp_lookup(next_hop, dst_mac)) return -1;
    }

    int icmp_len = (int)sizeof(struct icmp_hdr) + 8;
    int ip_total = (int)sizeof(struct ipv4_hdr) + icmp_len;
    uint8_t frame[sizeof(struct eth_hdr) + 64];
    if ((int)sizeof(struct eth_hdr) + ip_total > (int)sizeof(frame)) return -1;

    struct eth_hdr *eth = (struct eth_hdr *)frame;
    struct ipv4_hdr *ip = (struct ipv4_hdr *)(frame + sizeof(struct eth_hdr));
    struct icmp_hdr *icmp = (struct icmp_hdr *)(frame + sizeof(struct eth_hdr) + sizeof(struct ipv4_hdr));
    uint8_t *payload = (uint8_t *)icmp + sizeof(struct icmp_hdr);

    for (int i = 0; i < ETH_ALEN; i++) {
        eth->dst[i] = dst_mac[i];
        eth->src[i] = local_mac[i];
    }
    eth->ethertype = bswap16(ETH_P_IP);

    ip->ihl_version = 0x45U;
    ip->tos = 0;
    ip->total_len = bswap16((uint16_t)ip_total);
    ip->id = bswap16(seq);
    ip->frag_off = 0;
    ip->ttl = (ttl == 0U) ? 64U : ttl;
    ip->protocol = IPPROTO_ICMP;
    ip->checksum = 0;
    ip->src_ip = bswap32(local_ip);
    ip->dst_ip = bswap32(dst_ip_host);
    ip->checksum = net_checksum16(ip, (int)sizeof(struct ipv4_hdr));

    icmp->type = ICMP_ECHO_REQUEST;
    icmp->code = 0;
    icmp->checksum = 0;
    icmp->id = bswap16(ident);
    icmp->seq = bswap16(seq);
    for (int i = 0; i < 8; i++) payload[i] = (uint8_t)('a' + (i & 7));
    icmp->checksum = net_checksum16(icmp, icmp_len);

    virtio_net_send_packet(frame, (int)sizeof(struct eth_hdr) + ip_total);
    return 0;
}

void net_poll(void) {
    virtio_net_poll();
}

void net_send_ipv4_tcp(uint32_t dst_ip_host, uint16_t src_port_be, uint16_t dst_port_be,
                       uint32_t seq, uint32_t ack, uint8_t flags,
                       const uint8_t *payload, int payload_len) {
    if (payload_len < 0) payload_len = 0;
    if (payload_len > 1024) payload_len = 1024;

    uint8_t dst_mac[ETH_ALEN];
    uint32_t next_hop = select_next_hop(dst_ip_host);
    if (!arp_lookup(next_hop, dst_mac)) {
        send_arp_request(next_hop);
        for (int i = 0; i < ARP_POLL_SPINS; i++) {
            virtio_net_poll();
            if (arp_lookup(next_hop, dst_mac)) break;
        }
        if (!arp_lookup(next_hop, dst_mac)) {
            for (int i = 0; i < ETH_ALEN; i++) dst_mac[i] = 0xFFU;
        }
    }

    uint8_t frame[ETH_FRAME_MAX];
    struct eth_hdr *eth = (struct eth_hdr *)frame;
    struct ipv4_hdr *ip = (struct ipv4_hdr *)(frame + sizeof(struct eth_hdr));
    uint8_t *tcp = frame + sizeof(struct eth_hdr) + sizeof(struct ipv4_hdr);

    for (int i = 0; i < ETH_ALEN; i++) {
        eth->dst[i] = dst_mac[i];
        eth->src[i] = local_mac[i];
    }
    eth->ethertype = bswap16(ETH_P_IP);

    int has_syn = ((flags & 0x02U) != 0U) ? 1 : 0;
    int tcp_hdr_len = has_syn ? 24 : 20;

    *(uint16_t *)(tcp + 0) = src_port_be;
    *(uint16_t *)(tcp + 2) = dst_port_be;
    *(uint32_t *)(tcp + 4) = bswap32(seq);
    *(uint32_t *)(tcp + 8) = bswap32(ack);
    tcp[12] = (uint8_t)((tcp_hdr_len / 4) << 4);
    tcp[13] = flags;
    *(uint16_t *)(tcp + 14) = bswap16(8192U);
    *(uint16_t *)(tcp + 16) = 0;
    *(uint16_t *)(tcp + 18) = 0;

    if (has_syn) {
        tcp[20] = 0x02U;
        tcp[21] = 0x04U;
        tcp[22] = 0x05U;
        tcp[23] = 0xB4U;
    }

    for (int i = 0; i < payload_len; i++) {
        tcp[tcp_hdr_len + i] = payload[i];
    }

    uint16_t tcp_len = (uint16_t)(tcp_hdr_len + payload_len);
    *(uint16_t *)(tcp + 16) = tcp_checksum16(local_ip, dst_ip_host, tcp, tcp_len);

    uint16_t ip_total = (uint16_t)(sizeof(struct ipv4_hdr) + tcp_len);
    ip->ihl_version = (uint8_t)((IP_VERSION_4 << 4) | IP_IHL_WORDS);
    ip->tos = 0;
    ip->total_len = bswap16(ip_total);
    ip->id = bswap16(ip_ident_counter++);
    ip->frag_off = 0;
    ip->ttl = IP_DEFAULT_TTL;
    ip->protocol = IPPROTO_TCP;
    ip->checksum = 0;
    ip->src_ip = bswap32(local_ip);
    ip->dst_ip = bswap32(dst_ip_host);
    ip->checksum = net_checksum16(ip, (int)sizeof(struct ipv4_hdr));

    if (flags == 0x02U) terminal_print("[TCP] Sending SYN.\n");
    virtio_net_send_packet(frame, (int)(sizeof(struct eth_hdr) + ip_total));
}

static void net_hexdump(const char *tag, const uint8_t *buf, size_t len, size_t max_bytes) {
    static const char hex[] = "0123456789ABCDEF";
    char line[80];
    size_t cap = len < max_bytes ? len : max_bytes;

    if (tag) terminal_print(tag);
    for (size_t off = 0U; off < cap; off += 16U) {
        int pos = 0;
        line[pos++] = ' ';
        line[pos++] = ' ';
        for (size_t shift = 12U; ; shift -= 4U) {
            line[pos++] = hex[(off >> shift) & 0xFU];
            if (shift == 0U) break;
        }
        line[pos++] = ':';
        for (size_t i = 0U; i < 16U; i++) {
            if ((i % 4U) == 0U) line[pos++] = ' ';
            if (off + i < cap) {
                uint8_t b = buf[off + i];
                line[pos++] = hex[(b >> 4) & 0xFU];
                line[pos++] = hex[b & 0xFU];
            } else {
                line[pos++] = ' ';
                line[pos++] = ' ';
            }
        }
        line[pos++] = '\n';
        line[pos] = '\0';
        terminal_print(line);
    }
}

void net_handle_packet(void *packet, int length) {
    if (!packet || length <= 0) return;
    net_hexdump("[NET RX] ", (const uint8_t *)packet, (size_t)length, 96U);
    if (length < (int)sizeof(struct eth_hdr)) return;
    const uint8_t *frame = (const uint8_t *)packet;
    const struct eth_hdr *eth = (const struct eth_hdr *)frame;
    uint16_t etype = bswap16(eth->ethertype);

    if (etype == ETH_P_ARP && length >= (int)(sizeof(struct eth_hdr) + sizeof(struct arp_pkt))) {
        const struct arp_pkt *arp = (const struct arp_pkt *)(frame + sizeof(struct eth_hdr));
        uint16_t op = bswap16(arp->oper);
        uint32_t spa_host = bswap32(arp->spa);
        uint32_t tpa_host = bswap32(arp->tpa);

        arp_update(spa_host, arp->sha);
        terminal_print("[ARP] Resolved MAC.\n");

        if (op == ARP_OP_REQUEST && local_ip != 0U && tpa_host == local_ip) {
            uint8_t reply_frame[sizeof(struct eth_hdr) + sizeof(struct arp_pkt)];
            struct eth_hdr *reth = (struct eth_hdr *)reply_frame;
            struct arp_pkt *rarp = (struct arp_pkt *)(reply_frame + sizeof(struct eth_hdr));
            for (int i = 0; i < ETH_ALEN; i++) {
                reth->dst[i] = arp->sha[i];
                reth->src[i] = local_mac[i];
                rarp->sha[i] = local_mac[i];
                rarp->tha[i] = arp->sha[i];
            }
            reth->ethertype = bswap16(ETH_P_ARP);
            rarp->htype = bswap16(ARP_HTYPE_ETH);
            rarp->ptype = bswap16(ETH_P_IP);
            rarp->hlen = ETH_ALEN;
            rarp->plen = 4;
            rarp->oper = bswap16(ARP_OP_REPLY);
            rarp->spa = bswap32(local_ip);
            rarp->tpa = arp->spa;
            virtio_net_send_packet(reply_frame, (int)sizeof(reply_frame));
        }
        return;
    }

    if (etype == ETH_P_IP && length >= (int)(sizeof(struct eth_hdr) + sizeof(struct ipv4_hdr))) {
        const struct ipv4_hdr *ip = (const struct ipv4_hdr *)(frame + sizeof(struct eth_hdr));
        int ihl = (ip->ihl_version & 0x0F) * 4;
        if (ihl < 20 || length < (int)sizeof(struct eth_hdr) + ihl) return;

        uint16_t ip_len = bswap16(ip->total_len);
        if (ip_len < ihl || (int)sizeof(struct eth_hdr) + ip_len > length) return;

        uint32_t src_host = bswap32(ip->src_ip);
        uint32_t dst_host = bswap32(ip->dst_ip);
        terminal_print("[IP] rx ipv4 packet.\n");
        if (dst_host != local_ip && dst_host != IP_BROADCAST_HOST && local_ip != 0U) return;

        const uint8_t *l4 = frame + sizeof(struct eth_hdr) + ihl;
        int l4_len = (int)ip_len - ihl;

        if (ip->protocol == IPPROTO_ICMP && l4_len >= (int)sizeof(struct icmp_hdr)) {
            const struct icmp_hdr *icmp = (const struct icmp_hdr *)l4;
            if (icmp->type == ICMP_ECHO_REPLY) {
                icmp_echo_replies++;
            }
            if (icmp->type == ICMP_ECHO_REQUEST && local_ip != 0U) {
                uint8_t reply[ETH_FRAME_MAX];
                if (sizeof(struct eth_hdr) + ip_len <= sizeof(reply)) {
                    for (int i = 0; i < (int)sizeof(struct eth_hdr) + ip_len; i++) {
                        reply[i] = frame[i];
                    }
                    struct eth_hdr *reth = (struct eth_hdr *)reply;
                    struct ipv4_hdr *rip = (struct ipv4_hdr *)(reply + sizeof(struct eth_hdr));
                    struct icmp_hdr *ricmp = (struct icmp_hdr *)(reply + sizeof(struct eth_hdr) + ihl);
                    for (int i = 0; i < ETH_ALEN; i++) {
                        reth->dst[i] = eth->src[i];
                        reth->src[i] = local_mac[i];
                    }
                    rip->src_ip = bswap32(local_ip);
                    rip->dst_ip = bswap32(src_host);
                    rip->checksum = 0;
                    rip->checksum = net_checksum16(rip, ihl);

                    ricmp->type = ICMP_ECHO_REPLY;
                    ricmp->checksum = 0;
                    ricmp->checksum = net_checksum16(ricmp, l4_len);
                    virtio_net_send_packet(reply, (int)sizeof(struct eth_hdr) + ip_len);
                }
            }
        } else if (ip->protocol == IPPROTO_UDP && l4_len >= 8) {
            uint16_t usrc_be = *(const uint16_t *)(l4 + 0);
            uint16_t udst_be = *(const uint16_t *)(l4 + 2);
            uint16_t ulen = bswap16(*(const uint16_t *)(l4 + 4));
            if (ulen >= 8 && ulen <= (uint16_t)l4_len) {
                dhcp_on_udp_packet(usrc_be, udst_be, l4 + 8, (int)ulen - 8);
                dns_on_udp_packet(usrc_be, l4 + 8, (int)ulen - 8);
            }
        } else if (ip->protocol == IPPROTO_TCP && l4_len >= 20) {
            uint16_t src_p_be = *(const uint16_t *)(l4 + 0);
            uint16_t dst_p_be = *(const uint16_t *)(l4 + 2);
            socket_on_tcp_segment(src_host, src_p_be, dst_p_be, l4, l4_len);
        }
    }
}

void net_driver_init(void) {
    virtio_net_driver_init();
    virtio_net_get_mac(local_mac);
}

void net_stack_init(void) {
    net_subsystem_init();
}
