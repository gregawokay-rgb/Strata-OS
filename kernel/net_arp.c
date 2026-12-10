#include "../include/net.h"
#include "../include/terminal.h"

// Ethernet and ARP header structures
struct ethernet_header {
    unsigned char  dest_mac[6];
    unsigned char  src_mac[6];
    unsigned short ethertype;
} __attribute__((packed));

struct arp_packet {
    unsigned short hardware_type;
    unsigned short protocol_type;
    unsigned char  hardware_len;
    unsigned char  protocol_len;
    unsigned short opcode;
    unsigned char  sender_mac[6];
    unsigned char  sender_ip[4];
    unsigned char  target_mac[6];
    unsigned char  target_ip[4];
} __attribute__((packed));

void send_arp_request(unsigned char *target_ip) {
    struct ethernet_header eth;
    struct arp_packet arp;

    // Set destination MAC to broadcast (FF:FF:FF:FF:FF:FF)
    for (int i = 0; i < 6; i++) {
        eth.dest_mac[i] = 0xFF;
        arp.target_mac[i] = 0x00; // Unknown target MAC for ARP request
    }

    // Set source MAC (Example Strata OS MAC: 52:54:00:12:34:56)
    unsigned char src_mac[6] = {0x52, 0x54, 0x00, 0x12, 0x34, 0x56};
    for (int i = 0; i < 6; i++) {
        eth.src_mac[i] = src_mac[i];
        arp.sender_mac[i] = src_mac[i];
    }

    eth.ethertype = 0x0806; // ARP EtherType (big-endian 0x0806)

    arp.hardware_type = 0x0100; // Ethernet (1 in big-endian representation for network order)
    arp.protocol_type = 0x0008; // IPv4 (0x0800 in network order)
    arp.hardware_len  = 6;
    arp.protocol_len  = 4;
    arp.opcode        = 0x0100; // ARP Request (1 in big-endian)

    // Set sender IP (e.g., 10.0.2.15 for QEMU default)
    arp.sender_ip[0] = 10; arp.sender_ip[1] = 0; arp.sender_ip[2] = 2; arp.sender_ip[3] = 15;

    // Set target IP
    for (int i = 0; i < 4; i++) {
        arp.target_ip[i] = target_ip[i];
    }

    terminal_print("[Net] ARP Request constructed and ready for transmission.\n");
}
