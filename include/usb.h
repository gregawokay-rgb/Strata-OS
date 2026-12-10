#ifndef USB_H
#define USB_H

#include <stdint.h>

#define USB_MAX_CONTROLLERS 8
#define USB_MAX_DEVICES     16
#define USB_MAX_ENDPOINTS   32

typedef enum {
    USB_HC_UNKNOWN = 0,
    USB_HC_UHCI    = 1,
    USB_HC_OHCI    = 2,
    USB_HC_EHCI    = 3,
    USB_HC_XHCI    = 4
} usb_hc_type_t;

typedef struct {
    int active;
    uint8_t bus;
    uint8_t slot;
    uint8_t func;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t prog_if;
    usb_hc_type_t hc_type;
    uint64_t bar0;
    int is_mmio;
    uint8_t num_ports;
} usb_controller_t;

typedef struct {
    int active;
    uint8_t address;
    uint8_t controller_idx;
    uint8_t port;
    uint8_t hub_dev_idx;
    uint8_t low_speed;
    uint8_t max_pkt0;
    uint8_t dev_class;
    uint8_t subclass;
    uint8_t protocol;
    uint16_t vendor_id;
    uint16_t product_id;
    uint8_t config_value;
    uint8_t is_hub;
    uint8_t hub_ports;
    uint8_t hid_iface;
    uint8_t hid_proto;
    uint8_t hid_ep_in;
    uint16_t hid_ep_mps;
    uint8_t hid_toggle;
    uint8_t msc_iface;
    uint8_t msc_ep_in;
    uint16_t msc_ep_in_mps;
    uint8_t msc_toggle_in;
    uint8_t msc_ep_out;
    uint16_t msc_ep_out_mps;
    uint8_t msc_toggle_out;
    uint64_t msc_block_count;
    uint32_t msc_block_size;
    uint8_t msc_sense_key;
    uint8_t msc_asc;
    uint8_t msc_ascq;
} usb_device_t;

typedef struct {
    int active;
    uint8_t dev_addr;
    uint8_t ep_num;
    uint8_t dir_in;
    uint8_t attr;
    uint16_t max_packet_size;
    uint8_t interval;
    uint8_t toggle;
} usb_endpoint_info_t;

void usb_init(void);
void usb_poll(void);
int usb_get_controller_count(void);
const usb_controller_t *usb_get_controller(int index);
int usb_get_device_count(void);
const usb_device_t *usb_get_device(int index);
int usb_get_endpoint_count(void);
const usb_endpoint_info_t *usb_get_endpoint(int index);
void usb_hid_feed_keyboard_report(uint8_t modifiers, uint8_t keycode);
void usb_hid_feed_mouse_report(uint8_t buttons, int8_t dx, int8_t dy);

int usb_msc_is_ready(void);
int usb_msc_capacity(uint32_t *block_count, uint32_t *block_size);
int usb_msc_capacity64(uint64_t *block_count, uint32_t *block_size);
int usb_msc_test_unit_ready(void);
int usb_msc_request_sense(uint8_t *sense_key, uint8_t *asc, uint8_t *ascq);
int usb_msc_read_sectors(uint32_t lba, uint16_t count, uint8_t *buf);
int usb_msc_write_sectors(uint32_t lba, uint16_t count, const uint8_t *buf);

#endif
