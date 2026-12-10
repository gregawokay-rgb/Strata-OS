#ifndef NET_DRIVER_HOOK_H
#define NET_DRIVER_HOOK_H

// Low-level VirtIO-net transmission function provided by your hardware driver
extern void virtio_net_send_packet(void *packet_data, int length);

// Generic wrapper to transmit any assembled packet dynamically
static inline void net_send_raw_packet(void *packet, int length) {
    if (packet && length > 0) {
        virtio_net_send_packet(packet, length);
    }
}

#endif
