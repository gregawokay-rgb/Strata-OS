#include "../include/net.h"
#include "../include/terminal.h"

struct iphdr {
    unsigned char  ihl_version;
    unsigned char  tos;
    unsigned short total_length;
    unsigned short id;
    unsigned short frag_off;
    unsigned char  ttl;
    unsigned char  protocol;
    unsigned short checksum;
    unsigned int   source_ip;
    unsigned int   dest_ip;
} __attribute__((packed));

struct icmphdr {
    unsigned char  type;
    unsigned char  code;
    unsigned short checksum;
    unsigned short identifier;
    unsigned short sequence;
} __attribute__((packed));

// Standard Internet Checksum function
static unsigned short calculate_checksum(void *buffer, int length) {
    unsigned short *buf = (unsigned short *)buffer;
    unsigned int sum = 0;
    
    while (length > 1) {
        sum += *buf++;
        length -= 2;
    }
    
    if (length == 1) {
        sum += *(unsigned char *)buf;
    }
    
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    return (unsigned short)(~sum);
}

void send_icmp_echo_request(unsigned int dest_ip) {
    struct iphdr ip;
    struct icmphdr icmp;

    // 1. Populate ICMP Echo Request header (Type 8, Code 0)
    icmp.type = 8;
    icmp.code = 0;
    icmp.identifier = 0x1234;
    icmp.sequence = 0x0100;
    icmp.checksum = 0;
    icmp.checksum = calculate_checksum(&icmp, sizeof(struct icmphdr));

    // 2. Populate IPv4 header
    ip.ihl_version = (4 << 4) | (sizeof(struct iphdr) / 4); // IPv4, Header length 5 words
    ip.tos = 0;
    ip.total_length = sizeof(struct iphdr) + sizeof(struct icmphdr);
    ip.id = 0xABCD;
    ip.frag_off = 0;
    ip.ttl = 64;
    ip.protocol = 1; // Protocol 1 = ICMP
    ip.checksum = 0;
    ip.source_ip = (10 << 24) | (0 << 16) | (2 << 8) | 15; // 10.0.2.15 (QEMU default IP)
    ip.dest_ip = dest_ip;
    ip.checksum = calculate_checksum(&ip, sizeof(struct iphdr));

    terminal_print("[Net] ICMP Echo Request packet assembled and ready to transmit.\n");
}
