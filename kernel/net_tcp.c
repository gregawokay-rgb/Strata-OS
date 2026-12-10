#include "../include/net.h"
#include "../include/terminal.h"

struct tcphdr {
    unsigned short source_port;
    unsigned short dest_port;
    unsigned int   sequence;
    unsigned int   ack_number;
    unsigned char  data_offset_reserved;
    unsigned char  flags;
    unsigned short window_size;
    unsigned short checksum;
    unsigned int   urgent_pointer;
} __attribute__((packed));

// TCP Flag Constants
#define TCP_FIN 0x01
#define TCP_SYN 0x02
#define TCP_RST 0x04
#define TCP_PSH 0x08
#define TCP_ACK 0x10
#define TCP_URG 0x20

void send_tcp_syn(unsigned int dest_ip, unsigned short dest_port, unsigned short source_port) {
    struct tcphdr tcp;

    // 1. Populate TCP Header fields for connection initiation
    tcp.source_port = source_port;
    tcp.dest_port = dest_port;
    tcp.sequence = 0x12345678; // Initial Sequence Number (ISN)
    tcp.ack_number = 0;        // No acknowledgment yet on initial SYN
    tcp.data_offset_reserved = (sizeof(struct tcphdr) / 4) << 4; // Header length in 32-bit words
    tcp.flags = TCP_SYN;       // Set SYN flag to start 3-way handshake
    tcp.window_size = 8192;    // Standard TCP window size
    tcp.checksum = 0;          // TODO: Compute pseudo-header TCP checksum
    tcp.urgent_pointer = 0;

    terminal_print("[Net] TCP SYN packet constructed for handshake initiation.\n");
}
