#ifndef NET_H
#define NET_H

#include <stdint.h>

#define NET_IPV4_ADDR(a, b, c, d) \
    ((((uint32_t)(a) & 0xFFU) << 24) | \
     (((uint32_t)(b) & 0xFFU) << 16) | \
     (((uint32_t)(c) & 0xFFU) << 8)  | \
      ((uint32_t)(d) & 0xFFU))

#define NET_DEFAULT_LOCAL_IP  NET_IPV4_ADDR(10, 0, 2, 15)
#define NET_DEFAULT_NETMASK   NET_IPV4_ADDR(255, 255, 255, 0)
#define NET_DEFAULT_GATEWAY   NET_IPV4_ADDR(10, 0, 2, 2)
#define NET_DEFAULT_DNS_IP    NET_IPV4_ADDR(10, 0, 2, 3)
#define NET_DEFAULT_DNS_PORT  53U
#define NET_DEFAULT_DNS_SPORT 53000U

void net_driver_init(void);
void net_stack_init(void);
void net_poll(void);
int net_send_icmp_echo(uint32_t dst_ip_host, uint8_t ttl, uint16_t ident, uint16_t seq);
unsigned int net_get_icmp_echo_replies(void);

void virtio_net_send_packet(void *packet_data, int length);
void send_arp_request(unsigned int target_ip);
void send_icmp_echo_request(unsigned int dest_ip);
void net_handle_packet(void *packet, int length);

void net_set_ipv4_config(uint32_t local_ip_host, uint32_t netmask_host, uint32_t gateway_ip_host);
void net_get_ipv4_config(uint32_t *out_local_ip_host, uint32_t *out_netmask_host, uint32_t *out_gateway_ip_host);
void net_set_dns_server(uint32_t dns_ip_host, uint16_t dns_port_host);
void net_get_dns_server(uint32_t *out_dns_ip_host, uint16_t *out_dns_port_host);
int net_resolve_ipv4(const char *host, uint32_t *out_ip_host);
int net_dhcp_configure(void);

#endif
