#include "../include/net.h"
#include "../include/io.h"

#define PCI_CONFIG_ADDRESS 0x0CF8
#define PCI_CONFIG_DATA    0x0CFC

#define VIRTIO_VENDOR_ID   0x1AF4
#define VIRTIO_NET_DEVICE  0x1000 // Legacy VirtIO Network device ID

static unsigned int net_io_base = 0;

unsigned int pci_read_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset) {
    unsigned int address = (1U << 31) | 
                           ((unsigned int)bus << 16) | 
                           ((unsigned int)slot << 11) | 
                           ((unsigned int)func << 8) | 
                           (offset & 0xFC);
    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

void pci_write_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset, unsigned int value) {
    unsigned int address = (1U << 31) | 
                           ((unsigned int)bus << 16) | 
                           ((unsigned int)slot << 11) | 
                           ((unsigned int)func << 8) | 
                           (offset & 0xFC);
    outl(PCI_CONFIG_ADDRESS, address);
    outl(PCI_CONFIG_DATA, value);
}

void net_driver_init(void) {
    for (unsigned int bus = 0; bus < 256; bus++) {
        for (unsigned int slot = 0; slot < 32; slot++) {
            for (unsigned int func = 0; func < 8; func++) {
                unsigned int vendor_device = pci_read_config(bus, slot, func, 0x00);
                unsigned short vendor_id = vendor_device & 0xFFFF;
                unsigned short device_id = (vendor_device >> 16) & 0xFFFF;

                if (vendor_id == 0xFFFF) {
                    continue;
                }

                if (vendor_id == VIRTIO_VENDOR_ID && device_id == VIRTIO_NET_DEVICE) {
                    unsigned int bar0 = pci_read_config(bus, slot, func, 0x10);
                    unsigned int command_reg = pci_read_config(bus, slot, func, 0x04);
                    command_reg |= 0x05; // Enable Bus Mastering and I/O Space
                    pci_write_config(bus, slot, func, 0x04, command_reg);

                    if (bar0 & 0x1) {
                        net_io_base = bar0 & ~0x3;
                    } else {
                        net_io_base = bar0 & ~0xF;
                    }
                    return;
                }
            }
        }
    }
}
