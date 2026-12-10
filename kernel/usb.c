#include <stdint.h>
#include "../include/usb.h"
#include "../include/terminal.h"

#define PCI_BUS_SCAN_MAX          32U
#define PCI_SLOT_SCAN_MAX         32U
#define PCI_FUNC_SCAN_MAX         8U

#define PCI_REG_VENDOR_DEVICE     0x00U
#define PCI_REG_COMMAND           0x04U
#define PCI_REG_CLASS_REV         0x08U
#define PCI_REG_HEADER_TYPE       0x0EU
#define PCI_REG_BAR0              0x10U
#define PCI_REG_BAR1              0x14U
#define PCI_REG_LEGSUP            0xC0U

#define PCI_CMD_IO_SPACE          0x0001U
#define PCI_CMD_MEM_SPACE         0x0002U
#define PCI_CMD_BUS_MASTER        0x0004U
#define PCI_BAR_IO_BIT            0x0001U
#define PCI_BAR_MEM_TYPE_MASK     0x0006U
#define PCI_BAR_MEM_64BIT         0x0004U
#define PCI_IO_BASE_MASK          0xFFE0U

#define PCI_CLASS_SERIAL_BUS      0x0CU
#define PCI_SUBCLASS_USB          0x03U

#define USB_PROGIF_UHCI           0x00U
#define USB_PROGIF_OHCI           0x10U
#define USB_PROGIF_EHCI           0x20U
#define USB_PROGIF_XHCI           0x30U

#define UHCI_REG_USBCMD           0x00U
#define UHCI_REG_USBSTS           0x02U
#define UHCI_REG_USBINTR          0x04U
#define UHCI_REG_FRNUM            0x06U
#define UHCI_REG_FRBASEADD        0x08U
#define UHCI_REG_PORTSC1          0x10U
#define UHCI_REG_PORTSC2          0x12U

#define UHCI_CMD_RS               0x0001U
#define UHCI_CMD_HCRESET          0x0002U
#define UHCI_CMD_CF               0x0040U
#define UHCI_CMD_MAXP             0x0080U

#define UHCI_STS_USBINT           0x0001U
#define UHCI_STS_ERRINT           0x0002U
#define UHCI_STS_HSE              0x0010U

#define UHCI_PORTSC_CCS           0x0001U
#define UHCI_PORTSC_CSC           0x0002U
#define UHCI_PORTSC_PE            0x0004U
#define UHCI_PORTSC_PEC           0x0008U
#define UHCI_PORTSC_LS_MASK       0x0030U
#define UHCI_PORTSC_RESET         0x0200U

#define EHCI_CAP_CAPLENGTH        0x00U
#define EHCI_CAP_HCSPARAMS        0x04U
#define EHCI_OP_USBCMD            0x00U
#define EHCI_OP_USBSTS            0x04U
#define EHCI_OP_USBINTR           0x08U
#define EHCI_OP_FRINDEX           0x0CU
#define EHCI_OP_PERIODICLISTBASE  0x14U
#define EHCI_OP_ASYNCLISTADDR     0x18U
#define EHCI_OP_CONFIGFLAG        0x40U
#define EHCI_OP_PORTSC_BASE       0x44U

#define EHCI_CMD_RUN              0x00000001U
#define EHCI_CMD_HCRESET          0x00000002U
#define EHCI_CMD_PERIODIC_EN      0x00000010U
#define EHCI_CMD_ASYNC_EN         0x00000020U
#define EHCI_PORTSC_CCS           0x00000001U
#define EHCI_PORTSC_CSC           0x00000002U
#define EHCI_PORTSC_PE            0x00000004U
#define EHCI_PORTSC_PEC           0x00000008U
#define EHCI_PORTSC_RESET         0x00000100U
#define EHCI_PORTSC_PP            0x00001000U

#define XHCI_CAP_CAPLENGTH        0x00U
#define XHCI_CAP_HCSPARAMS1       0x04U
#define XHCI_CAP_DBOFF            0x14U
#define XHCI_CAP_RTSOFF           0x18U
#define XHCI_OP_USBCMD            0x00U
#define XHCI_OP_USBSTS            0x04U
#define XHCI_OP_PORTSC_BASE       0x400U
#define XHCI_CMD_RUN              0x00000001U
#define XHCI_CMD_HCRESET          0x00000002U
#define XHCI_PORTSC_CCS           0x00000001U
#define XHCI_PORTSC_PED           0x00000002U
#define XHCI_PORTSC_CSC           0x00020000U

#define UHCI_FRAME_COUNT          1024U
#define UHCI_PTR_TERMINATE        0x00000001U
#define UHCI_PTR_QH               0x00000002U
#define UHCI_PTR_DEPTH            0x00000004U

#define UHCI_TD_CTRL_LS           (1U << 26)
#define UHCI_TD_CTRL_IOS          (1U << 24)
#define UHCI_TD_CTRL_ACTIVE       (1U << 23)
#define UHCI_TD_CTRL_STALLED      (1U << 22)
#define UHCI_TD_CTRL_DBUF_ERR     (1U << 21)
#define UHCI_TD_CTRL_BABBLE       (1U << 20)
#define UHCI_TD_CTRL_CRC_TO       (1U << 18)
#define UHCI_TD_CTRL_BITSTUFF     (1U << 17)
#define UHCI_TD_CTRL_ACTLEN_MASK  0x000007FFU
#define UHCI_TD_CTRL_ERR_MASK     (UHCI_TD_CTRL_STALLED | UHCI_TD_CTRL_DBUF_ERR | \
                                   UHCI_TD_CTRL_BABBLE  | UHCI_TD_CTRL_CRC_TO   | \
                                   UHCI_TD_CTRL_BITSTUFF)

#define UHCI_PID_SETUP            0x2DU
#define UHCI_PID_IN               0x69U
#define UHCI_PID_OUT              0xE1U

#define USB_REQ_GET_STATUS        0x00U
#define USB_REQ_CLEAR_FEATURE     0x01U
#define USB_REQ_SET_FEATURE       0x03U
#define USB_REQ_SET_ADDRESS       0x05U
#define USB_REQ_GET_DESCRIPTOR    0x06U
#define USB_REQ_SET_CONFIG        0x09U

#define USB_DESC_DEVICE           0x01U
#define USB_DESC_CONFIG           0x02U
#define USB_DESC_INTERFACE        0x04U
#define USB_DESC_ENDPOINT         0x05U
#define USB_DESC_HUB              0x29U

#define HUB_PORT_FEAT_POWER       8U
#define HUB_PORT_FEAT_RESET       4U
#define HUB_PORT_STAT_CONNECTION  0x0001U
#define HUB_PORT_STAT_ENABLE      0x0002U
#define HUB_PORT_STAT_LOW_SPEED   0x0200U

#define USB_CLASS_HID             0x03U
#define USB_SUBCLASS_BOOT_HID     0x01U
#define USB_PROTO_KEYBOARD        0x01U
#define USB_PROTO_MOUSE           0x02U

#define USB_CLASS_MSC             0x08U
#define USB_SUBCLASS_SCSI         0x06U
#define USB_PROTO_BOT             0x50U

#define USB_CLASS_HUB             0x09U

#define CBW_SIGNATURE             0x43425355U
#define CSW_SIGNATURE             0x53425355U
#define CBW_FLAG_OUT              0x00U
#define CBW_FLAG_IN               0x80U

#define SCSI_TEST_UNIT_READY      0x00U
#define SCSI_REQUEST_SENSE        0x03U
#define SCSI_MODE_SENSE_6         0x1AU
#define SCSI_READ_CAPACITY_10     0x25U
#define SCSI_READ_10              0x28U
#define SCSI_WRITE_10             0x2AU

#define UHCI_RESET_SPINS          120000
#define UHCI_PORT_SETTLE_SPINS    60000
#define UHCI_TD_TIMEOUT_SPINS     350000

typedef struct __attribute__((aligned(16))) {
    uint32_t link_ptr;
    uint32_t ctrl_sts;
    uint32_t token;
    uint32_t buffer_ptr;
    uint32_t reserved[4];
} uhci_td_t;

typedef struct __attribute__((aligned(16))) {
    uint32_t head_link_ptr;
    uint32_t element_link_ptr;
    uint32_t reserved[2];
} uhci_qh_t;

typedef struct __attribute__((packed)) {
    uint8_t  bmRequestType;
    uint8_t  bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} usb_setup_pkt_t;

typedef struct __attribute__((packed)) {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint16_t bcdUSB;
    uint8_t  bDeviceClass;
    uint8_t  bDeviceSubClass;
    uint8_t  bDeviceProtocol;
    uint8_t  bMaxPacketSize0;
    uint16_t idVendor;
    uint16_t idProduct;
    uint16_t bcdDevice;
    uint8_t  iManufacturer;
    uint8_t  iProduct;
    uint8_t  iSerialNumber;
    uint8_t  bNumConfigurations;
} usb_device_desc_t;

typedef struct __attribute__((packed)) {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint16_t wTotalLength;
    uint8_t  bNumInterfaces;
    uint8_t  bConfigurationValue;
    uint8_t  iConfiguration;
    uint8_t  bmAttributes;
    uint8_t  bMaxPower;
} usb_config_desc_t;

typedef struct __attribute__((packed)) {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint8_t  bInterfaceNumber;
    uint8_t  bAlternateSetting;
    uint8_t  bNumEndpoints;
    uint8_t  bInterfaceClass;
    uint8_t  bInterfaceSubClass;
    uint8_t  bInterfaceProtocol;
    uint8_t  iInterface;
} usb_iface_desc_t;

typedef struct __attribute__((packed)) {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint8_t  bEndpointAddress;
    uint8_t  bmAttributes;
    uint16_t wMaxPacketSize;
    uint8_t  bInterval;
} usb_endpoint_desc_t;

typedef struct __attribute__((packed)) {
    uint8_t  bDescLength;
    uint8_t  bDescriptorType;
    uint8_t  bNbrPorts;
    uint16_t wHubCharacteristics;
    uint8_t  bPwrOn2PwrGood;
    uint8_t  bHubContrCurrent;
} usb_hub_desc_t;

typedef struct __attribute__((packed)) {
    uint32_t dCBWSignature;
    uint32_t dCBWTag;
    uint32_t dCBWDataTransferLength;
    uint8_t  bmCBWFlags;
    uint8_t  bCBWLUN;
    uint8_t  bCBWCBLength;
    uint8_t  CBWCB[16];
} usb_msc_cbw_t;

typedef struct __attribute__((packed)) {
    uint32_t dCSWSignature;
    uint32_t dCSWTag;
    uint32_t dCSWDataResidue;
    uint8_t  bCSWStatus;
} usb_msc_csw_t;

static usb_controller_t controllers[USB_MAX_CONTROLLERS];
static int controller_count = 0;

static usb_device_t devices[USB_MAX_DEVICES];
static int device_count = 0;
static uint8_t next_usb_addr = 1U;

static usb_endpoint_info_t endpoints[USB_MAX_ENDPOINTS];
static int endpoint_count = 0;

__attribute__((aligned(4096))) static uint32_t uhci_frame_list[UHCI_FRAME_COUNT];
__attribute__((aligned(4096))) static uint32_t ehci_periodic_list[UHCI_FRAME_COUNT];
__attribute__((aligned(32)))   static uhci_qh_t uhci_ctrl_qh;
__attribute__((aligned(32)))   static uhci_qh_t uhci_intr_qh;
__attribute__((aligned(16)))   static uhci_td_t uhci_ctrl_tds[18];
__attribute__((aligned(16)))   static uhci_td_t uhci_intr_td;
__attribute__((aligned(16)))   static uhci_td_t uhci_bulk_tds[16];
__attribute__((aligned(16)))   static usb_setup_pkt_t uhci_setup_dma;
__attribute__((aligned(64)))   static uint8_t uhci_data_dma[256];
__attribute__((aligned(64)))   static uint8_t uhci_intr_dma[16];
__attribute__((aligned(64)))   static uint8_t uhci_bulk_dma[512];
__attribute__((aligned(16)))   static usb_msc_cbw_t uhci_cbw_dma;
__attribute__((aligned(16)))   static usb_msc_csw_t uhci_csw_dma;

static uint16_t uhci_io_base = 0;
static uint8_t  uhci_ctrl_idx = 0;
static int      uhci_active = 0;
static uint16_t prev_port1_sc = 0;
static uint16_t prev_port2_sc = 0;

static volatile uint8_t *ehci_cap_base = 0;
static volatile uint32_t *ehci_op_base = 0;
static uint8_t ehci_num_ports = 0U;
static int ehci_active = 0;

static volatile uint8_t *xhci_cap_base = 0;
static volatile uint32_t *xhci_op_base = 0;
static uint8_t xhci_num_ports = 0U;
static int xhci_active = 0;

static uint8_t  prev_hid_key = 0;
static uint8_t  prev_mouse_buttons = 0;
static uint32_t cbw_tag_seq = 1U;

extern unsigned int pci_read_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset);
extern void pci_write_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset, unsigned int value);

static inline void outw(uint16_t port, uint16_t val) {
    __asm__ __volatile__("outw %0, %1" : : "a"(val), "Nd"(port));
}

static inline void outl(uint16_t port, uint32_t val) {
    __asm__ __volatile__("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint16_t inw(uint16_t port) {
    uint16_t ret;
    __asm__ __volatile__("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void io_pause(void) {
    __asm__ __volatile__("pause");
}

static inline uint32_t mmio_read32(volatile const void *base, uint32_t offset) {
    const volatile uint32_t *p = (const volatile uint32_t *)((uintptr_t)base + offset);
    return *p;
}

static inline void mmio_write32(volatile void *base, uint32_t offset, uint32_t val) {
    volatile uint32_t *p = (volatile uint32_t *)((uintptr_t)base + offset);
    *p = val;
}

static uint32_t dma_phys32(const void *ptr) {
    uintptr_t v = (uintptr_t)ptr;
    if (v > 0xFFFFFFFFULL) return 0U;
    return (uint32_t)v;
}

static uint32_t uhci_build_token(uint8_t pid, uint8_t dev_addr, uint8_t ep, uint8_t toggle, uint16_t len) {
    uint32_t act_len = (len == 0U) ? 0x7FFU : (uint32_t)((len - 1U) & 0x7FFU);
    return (act_len << 21) |
           ((uint32_t)(toggle & 1U) << 19) |
           ((uint32_t)(ep & 0x0FU) << 15) |
           ((uint32_t)(dev_addr & 0x7FU) << 8) |
           (uint32_t)pid;
}

static void uhci_setup_td(uhci_td_t *td, uint32_t next_ptr, uint32_t token,
                          const void *buf, uint8_t low_speed, int ioc) {
    uint32_t ctrl = UHCI_TD_CTRL_ACTIVE | (3U << 27);
    if (low_speed) ctrl |= UHCI_TD_CTRL_LS;
    if (ioc) ctrl |= UHCI_TD_CTRL_IOS;
    td->link_ptr = next_ptr;
    td->ctrl_sts = ctrl;
    td->token = token;
    td->buffer_ptr = buf ? dma_phys32(buf) : 0U;
    td->reserved[0] = 0U;
    td->reserved[1] = 0U;
    td->reserved[2] = 0U;
    td->reserved[3] = 0U;
}

static int uhci_wait_td_chain(uhci_td_t *first_td, uhci_td_t *last_td, uint32_t *out_last_cs) {
    uint32_t last_phys = dma_phys32(last_td);
    if (last_phys == 0U) return -1;

    for (int spin = 0; spin < UHCI_TD_TIMEOUT_SPINS; spin++) {
        uint16_t sts = inw((uint16_t)(uhci_io_base + UHCI_REG_USBSTS));
        if (sts & (UHCI_STS_USBINT | UHCI_STS_ERRINT | UHCI_STS_HSE)) {
            outw((uint16_t)(uhci_io_base + UHCI_REG_USBSTS), sts);
        }

        int any_active = 0;
        for (uhci_td_t *cur = first_td; ; ) {
            uint32_t cs = cur->ctrl_sts;
            if (cs & (UHCI_TD_CTRL_STALLED | UHCI_TD_CTRL_DBUF_ERR |
                      UHCI_TD_CTRL_BABBLE  | UHCI_TD_CTRL_CRC_TO |
                      UHCI_TD_CTRL_BITSTUFF)) {
                uhci_ctrl_qh.element_link_ptr = UHCI_PTR_TERMINATE;
                return -1;
            }
            if (cs & UHCI_TD_CTRL_ACTIVE) {
                any_active = 1;
            }
            if (out_last_cs) *out_last_cs = cs;
            uint32_t cur_phys = dma_phys32(cur);
            if (cur_phys == last_phys) break;
            if (cur->link_ptr & UHCI_PTR_TERMINATE) break;
            cur = (uhci_td_t *)(uintptr_t)(cur->link_ptr & ~0x0FU);
            if (!cur) break;
        }

        if (!any_active) {
            uhci_ctrl_qh.element_link_ptr = UHCI_PTR_TERMINATE;
            return 0;
        }
        io_pause();
    }

    uhci_ctrl_qh.element_link_ptr = UHCI_PTR_TERMINATE;
    return -1;
}

static int uhci_control_transfer(uint8_t dev_addr, uint8_t low_speed, uint8_t max_pkt,
                                 const usb_setup_pkt_t *setup, void *data_buf,
                                 uint16_t data_len, int dir_in) {
    if (!uhci_active || uhci_io_base == 0U || !setup) return -1;
    if (max_pkt == 0U) max_pkt = 8U;
    if (data_len > sizeof(uhci_data_dma)) return -1;

    uhci_setup_dma = *setup;
    if (!dir_in && data_buf && data_len > 0U) {
        const uint8_t *src = (const uint8_t *)data_buf;
        for (uint16_t i = 0; i < data_len; i++) {
            uhci_data_dma[i] = src[i];
        }
    }

    uint16_t data_tds = 0U;
    if (data_len > 0U) {
        data_tds = (uint16_t)((data_len + max_pkt - 1U) / max_pkt);
    }
    if ((uint32_t)data_tds + 2U > (uint32_t)(sizeof(uhci_ctrl_tds) / sizeof(uhci_ctrl_tds[0]))) {
        return -1;
    }

    uhci_ctrl_qh.element_link_ptr = UHCI_PTR_TERMINATE;
    for (int spin = 0; spin < 200; spin++) io_pause();

    uint32_t status_td_phys = dma_phys32(&uhci_ctrl_tds[1U + data_tds]);
    uint32_t next_after_setup = (data_tds > 0U) ? dma_phys32(&uhci_ctrl_tds[1]) : status_td_phys;

    uhci_setup_td(&uhci_ctrl_tds[0],
                  next_after_setup | UHCI_PTR_DEPTH,
                  uhci_build_token(UHCI_PID_SETUP, dev_addr, 0U, 0U, (uint16_t)sizeof(usb_setup_pkt_t)),
                  &uhci_setup_dma, low_speed, 0);

    uint8_t toggle = 1U;
    uint16_t rem = data_len;
    uint16_t offset = 0U;
    for (uint16_t i = 0; i < data_tds; i++) {
        uint16_t chunk = (rem > max_pkt) ? max_pkt : rem;
        uint32_t next_p = (i + 1U < data_tds)
            ? (dma_phys32(&uhci_ctrl_tds[2U + i]) | UHCI_PTR_DEPTH)
            : (status_td_phys | UHCI_PTR_DEPTH);
        uint8_t pid = dir_in ? UHCI_PID_IN : UHCI_PID_OUT;
        uhci_setup_td(&uhci_ctrl_tds[1U + i],
                      next_p,
                      uhci_build_token(pid, dev_addr, 0U, toggle, chunk),
                      &uhci_data_dma[offset], low_speed, 0);
        toggle ^= 1U;
        rem = (uint16_t)(rem - chunk);
        offset = (uint16_t)(offset + chunk);
    }

    uint8_t status_pid = dir_in ? UHCI_PID_OUT : UHCI_PID_IN;
    uhci_setup_td(&uhci_ctrl_tds[1U + data_tds],
                  UHCI_PTR_TERMINATE,
                  uhci_build_token(status_pid, dev_addr, 0U, 1U, 0U),
                  0, low_speed, 1);

    uhci_ctrl_qh.element_link_ptr = dma_phys32(&uhci_ctrl_tds[0]);
    int rc = uhci_wait_td_chain(&uhci_ctrl_tds[0], &uhci_ctrl_tds[1U + data_tds], 0);
    if (rc == 0 && dir_in && data_buf && data_len > 0U) {
        uint8_t *dst = (uint8_t *)data_buf;
        for (uint16_t i = 0; i < data_len; i++) {
            dst[i] = uhci_data_dma[i];
        }
    }
    return rc;
}

static int uhci_bulk_transfer(uint8_t dev_addr, uint8_t ep, uint8_t low_speed,
                              uint16_t max_pkt, uint8_t *toggle, void *buf,
                              uint32_t len, int dir_in, uint32_t *out_transferred) {
    if (!uhci_active || uhci_io_base == 0U || !toggle) return -1;
    if (max_pkt == 0U) max_pkt = 64U;
    if (len > sizeof(uhci_bulk_dma)) return -1;

    if (!dir_in && buf && len > 0U) {
        const uint8_t *src = (const uint8_t *)buf;
        for (uint32_t i = 0; i < len; i++) {
            uhci_bulk_dma[i] = src[i];
        }
    }

    uint32_t td_count = (len == 0U) ? 1U : ((len + max_pkt - 1U) / max_pkt);
    if (td_count > (uint32_t)(sizeof(uhci_bulk_tds) / sizeof(uhci_bulk_tds[0]))) {
        return -1;
    }

    uhci_ctrl_qh.element_link_ptr = UHCI_PTR_TERMINATE;
    for (int spin = 0; spin < 100; spin++) io_pause();

    uint8_t pid = dir_in ? UHCI_PID_IN : UHCI_PID_OUT;
    uint32_t rem = len;
    uint32_t off = 0U;
    for (uint32_t i = 0; i < td_count; i++) {
        uint16_t chunk = (rem > max_pkt) ? max_pkt : (uint16_t)rem;
        uint32_t next_p = (i + 1U < td_count)
            ? (dma_phys32(&uhci_bulk_tds[i + 1U]) | UHCI_PTR_DEPTH)
            : UHCI_PTR_TERMINATE;
        uhci_setup_td(&uhci_bulk_tds[i],
                      next_p,
                      uhci_build_token(pid, dev_addr, ep, *toggle, chunk),
                      (chunk > 0U) ? &uhci_bulk_dma[off] : 0,
                      low_speed,
                      (i + 1U == td_count) ? 1 : 0);
        *toggle ^= 1U;
        rem -= chunk;
        off += chunk;
    }

    uhci_ctrl_qh.element_link_ptr = dma_phys32(&uhci_bulk_tds[0]);
    uint32_t last_cs = 0U;
    int rc = uhci_wait_td_chain(&uhci_bulk_tds[0], &uhci_bulk_tds[td_count - 1U], &last_cs);
    if (rc != 0) return -1;

    uint32_t actual = len;
    if (len > 0U) {
        uint32_t raw_act = (last_cs + 1U) & UHCI_TD_CTRL_ACTLEN_MASK;
        uint32_t last_chunk = ((len - 1U) % max_pkt) + 1U;
        if (raw_act <= last_chunk) {
            actual = (len - last_chunk) + raw_act;
        }
    }
    if (out_transferred) *out_transferred = actual;

    if (dir_in && buf && actual > 0U) {
        uint8_t *dst = (uint8_t *)buf;
        for (uint32_t i = 0; i < actual; i++) {
            dst[i] = uhci_bulk_dma[i];
        }
    }
    return 0;
}

static void record_endpoint_info(uint8_t dev_addr, uint8_t ep_addr, uint8_t attr,
                                 uint16_t mps, uint8_t interval) {
    if (endpoint_count >= USB_MAX_ENDPOINTS) return;
    usb_endpoint_info_t *ep = &endpoints[endpoint_count++];
    ep->active = 1;
    ep->dev_addr = dev_addr;
    ep->ep_num = (uint8_t)(ep_addr & 0x0FU);
    ep->dir_in = ((ep_addr & 0x80U) != 0U) ? 1U : 0U;
    ep->attr = (uint8_t)(attr & 0x03U);
    ep->max_packet_size = mps;
    ep->interval = interval;
    ep->toggle = 0U;
}

static usb_device_t *find_msc_device(void) {
    for (int i = 0; i < device_count; i++) {
        if (devices[i].active && devices[i].msc_ep_in != 0U && devices[i].msc_ep_out != 0U) {
            return &devices[i];
        }
    }
    return 0;
}

static int usb_msc_scsi_cmd_raw(usb_device_t *dev, const uint8_t *cdb, uint8_t cdb_len,
                                void *data_buf, uint32_t data_len, int dir_in,
                                uint8_t *out_csw_status) {
    if (!dev || !cdb || cdb_len == 0U || cdb_len > 16U) return -1;

    for (unsigned int i = 0; i < sizeof(uhci_cbw_dma); i++) {
        ((uint8_t *)&uhci_cbw_dma)[i] = 0U;
    }
    uhci_cbw_dma.dCBWSignature = CBW_SIGNATURE;
    uhci_cbw_dma.dCBWTag = cbw_tag_seq++;
    uhci_cbw_dma.dCBWDataTransferLength = data_len;
    uhci_cbw_dma.bmCBWFlags = (data_len > 0U) ? (dir_in ? CBW_FLAG_IN : CBW_FLAG_OUT) : CBW_FLAG_OUT;
    uhci_cbw_dma.bCBWLUN = 0U;
    uhci_cbw_dma.bCBWCBLength = cdb_len;
    for (uint8_t i = 0; i < cdb_len; i++) {
        uhci_cbw_dma.CBWCB[i] = cdb[i];
    }

    uint32_t xfer = 0U;
    if (uhci_bulk_transfer(dev->address, dev->msc_ep_out, dev->low_speed,
                           dev->msc_ep_out_mps, &dev->msc_toggle_out,
                           &uhci_cbw_dma, (uint32_t)sizeof(uhci_cbw_dma), 0, &xfer) != 0) {
        return -1;
    }

    if (data_len > 0U && data_buf) {
        if (uhci_bulk_transfer(dev->address,
                               dir_in ? dev->msc_ep_in : dev->msc_ep_out,
                               dev->low_speed,
                               dir_in ? dev->msc_ep_in_mps : dev->msc_ep_out_mps,
                               dir_in ? &dev->msc_toggle_in : &dev->msc_toggle_out,
                               data_buf, data_len, dir_in, &xfer) != 0) {
            return -1;
        }
    }

    for (unsigned int i = 0; i < sizeof(uhci_csw_dma); i++) {
        ((uint8_t *)&uhci_csw_dma)[i] = 0U;
    }
    uint32_t csw_xfer = 0U;
    if (uhci_bulk_transfer(dev->address, dev->msc_ep_in, dev->low_speed,
                           dev->msc_ep_in_mps, &dev->msc_toggle_in,
                           &uhci_csw_dma, (uint32_t)sizeof(uhci_csw_dma), 1, &csw_xfer) != 0) {
        return -1;
    }

    if (csw_xfer < sizeof(uhci_csw_dma) ||
        uhci_csw_dma.dCSWSignature != CSW_SIGNATURE ||
        uhci_csw_dma.dCSWTag != uhci_cbw_dma.dCBWTag) {
        return -1;
    }
    if (out_csw_status) *out_csw_status = uhci_csw_dma.bCSWStatus;
    return (uhci_csw_dma.bCSWStatus == 0U) ? 0 : -1;
}

static int msc_fetch_sense(usb_device_t *dev) {
    uint8_t sense[18];
    for (unsigned int i = 0; i < sizeof(sense); i++) sense[i] = 0U;
    uint8_t cdb[6] = { SCSI_REQUEST_SENSE, 0U, 0U, 0U, (uint8_t)sizeof(sense), 0U };
    uint8_t csw = 1U;
    if (usb_msc_scsi_cmd_raw(dev, cdb, 6U, sense, (uint32_t)sizeof(sense), 1, &csw) != 0) {
        return -1;
    }
    dev->msc_sense_key = (uint8_t)(sense[2] & 0x0FU);
    dev->msc_asc = sense[12];
    dev->msc_ascq = sense[13];
    return 0;
}

static int usb_msc_scsi_cmd(usb_device_t *dev, const uint8_t *cdb, uint8_t cdb_len,
                            void *data_buf, uint32_t data_len, int dir_in) {
    uint8_t csw = 0U;
    int rc = usb_msc_scsi_cmd_raw(dev, cdb, cdb_len, data_buf, data_len, dir_in, &csw);
    if (rc == 0) return 0;

    if (cdb[0] != SCSI_REQUEST_SENSE && csw == 1U) {
        if (msc_fetch_sense(dev) == 0 && dev->msc_sense_key == 0x06U) {
            /* UNIT ATTENTION (e.g., media change/reset): retry command once */
            return usb_msc_scsi_cmd_raw(dev, cdb, cdb_len, data_buf, data_len, dir_in, &csw);
        }
    }
    return -1;
}

static void msc_probe_device_commands(usb_device_t *dev) {
    uint8_t tur[6] = { SCSI_TEST_UNIT_READY, 0, 0, 0, 0, 0 };
    (void)usb_msc_scsi_cmd(dev, tur, 6U, 0, 0U, 0);

    uint8_t mode6[4];
    uint8_t ms_cdb[6] = { SCSI_MODE_SENSE_6, 0, 0x3FU, 0, (uint8_t)sizeof(mode6), 0 };
    (void)usb_msc_scsi_cmd(dev, ms_cdb, 6U, mode6, (uint32_t)sizeof(mode6), 1);

    uint8_t cap_buf[8];
    uint8_t rc_cdb[10] = { SCSI_READ_CAPACITY_10, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    if (usb_msc_scsi_cmd(dev, rc_cdb, 10U, cap_buf, 8U, 1) == 0) {
        uint32_t last_lba = ((uint32_t)cap_buf[0] << 24) |
                            ((uint32_t)cap_buf[1] << 16) |
                            ((uint32_t)cap_buf[2] << 8)  |
                            ((uint32_t)cap_buf[3]);
        uint32_t blk_size = ((uint32_t)cap_buf[4] << 24) |
                            ((uint32_t)cap_buf[5] << 16) |
                            ((uint32_t)cap_buf[6] << 8)  |
                            ((uint32_t)cap_buf[7]);
        if (blk_size == 0U) blk_size = 512U;
        dev->msc_block_count = (uint64_t)last_lba + 1ULL;
        dev->msc_block_size = blk_size;
    }
}

int usb_msc_test_unit_ready(void) {
    usb_device_t *dev = find_msc_device();
    if (!dev) return -1;
    uint8_t tur[6] = { SCSI_TEST_UNIT_READY, 0, 0, 0, 0, 0 };
    return usb_msc_scsi_cmd(dev, tur, 6U, 0, 0U, 0);
}

int usb_msc_request_sense(uint8_t *sense_key, uint8_t *asc, uint8_t *ascq) {
    usb_device_t *dev = find_msc_device();
    if (!dev) return -1;
    if (msc_fetch_sense(dev) != 0) return -1;
    if (sense_key) *sense_key = dev->msc_sense_key;
    if (asc) *asc = dev->msc_asc;
    if (ascq) *ascq = dev->msc_ascq;
    return 0;
}

int usb_msc_is_ready(void) {
    usb_device_t *dev = find_msc_device();
    return (dev && dev->msc_block_count > 0ULL) ? 1 : 0;
}

int usb_msc_capacity(uint32_t *block_count, uint32_t *block_size) {
    usb_device_t *dev = find_msc_device();
    if (!dev || dev->msc_block_count == 0ULL) return -1;
    if (block_count) {
        *block_count = (dev->msc_block_count > 0xFFFFFFFFULL)
            ? 0xFFFFFFFFU
            : (uint32_t)dev->msc_block_count;
    }
    if (block_size) *block_size = dev->msc_block_size;
    return 0;
}

int usb_msc_capacity64(uint64_t *block_count, uint32_t *block_size) {
    usb_device_t *dev = find_msc_device();
    if (!dev || dev->msc_block_count == 0ULL) return -1;
    if (block_count) *block_count = dev->msc_block_count;
    if (block_size)  *block_size = dev->msc_block_size;
    return 0;
}

int usb_msc_read_sectors(uint32_t lba, uint16_t count, uint8_t *buf) {
    usb_device_t *dev = find_msc_device();
    if (!dev || !buf || count == 0U) return -1;
    uint32_t blk_sz = dev->msc_block_size ? dev->msc_block_size : 512U;
    if (blk_sz != 512U) return -1;

    for (uint16_t i = 0; i < count; i++) {
        uint32_t cur_lba = lba + i;
        uint8_t cdb[10] = {
            SCSI_READ_10,
            0U,
            (uint8_t)((cur_lba >> 24) & 0xFFU),
            (uint8_t)((cur_lba >> 16) & 0xFFU),
            (uint8_t)((cur_lba >> 8)  & 0xFFU),
            (uint8_t)(cur_lba & 0xFFU),
            0U,
            0U,
            1U,
            0U
        };
        if (usb_msc_scsi_cmd(dev, cdb, 10U, buf + ((uint32_t)i * 512U), 512U, 1) != 0) {
            return -1;
        }
    }
    return 0;
}

int usb_msc_write_sectors(uint32_t lba, uint16_t count, const uint8_t *buf) {
    usb_device_t *dev = find_msc_device();
    if (!dev || !buf || count == 0U) return -1;
    uint32_t blk_sz = dev->msc_block_size ? dev->msc_block_size : 512U;
    if (blk_sz != 512U) return -1;

    for (uint16_t i = 0; i < count; i++) {
        uint32_t cur_lba = lba + i;
        uint8_t cdb[10] = {
            SCSI_WRITE_10,
            0U,
            (uint8_t)((cur_lba >> 24) & 0xFFU),
            (uint8_t)((cur_lba >> 16) & 0xFFU),
            (uint8_t)((cur_lba >> 8)  & 0xFFU),
            (uint8_t)(cur_lba & 0xFFU),
            0U,
            0U,
            1U,
            0U
        };
        if (usb_msc_scsi_cmd(dev, cdb, 10U, (void *)(buf + ((uint32_t)i * 512U)), 512U, 0) != 0) {
            return -1;
        }
    }
    return 0;
}

static usb_hc_type_t classify_hc(uint8_t prog_if) {
    if (prog_if == USB_PROGIF_UHCI) return USB_HC_UHCI;
    if (prog_if == USB_PROGIF_OHCI) return USB_HC_OHCI;
    if (prog_if == USB_PROGIF_EHCI) return USB_HC_EHCI;
    if (prog_if == USB_PROGIF_XHCI) return USB_HC_XHCI;
    return USB_HC_UNKNOWN;
}

static const char *hc_type_name(usb_hc_type_t t) {
    switch (t) {
        case USB_HC_UHCI: return "UHCI (USB 1.1)";
        case USB_HC_OHCI: return "OHCI (USB 1.1)";
        case USB_HC_EHCI: return "EHCI (USB 2.0)";
        case USB_HC_XHCI: return "xHCI (USB 3.x)";
        default:          return "USB HC";
    }
}

static void arm_hid_interrupt_td(usb_device_t *dev) {
    if (!dev || !dev->active || dev->hid_ep_in == 0U) return;
    uint16_t mps = dev->hid_ep_mps ? dev->hid_ep_mps : 8U;
    if (mps > sizeof(uhci_intr_dma)) mps = (uint16_t)sizeof(uhci_intr_dma);

    uhci_intr_qh.element_link_ptr = UHCI_PTR_TERMINATE;
    for (int spin = 0; spin < 100; spin++) io_pause();

    uhci_setup_td(&uhci_intr_td,
                  UHCI_PTR_TERMINATE,
                  uhci_build_token(UHCI_PID_IN, dev->address, dev->hid_ep_in, dev->hid_toggle, mps),
                  uhci_intr_dma, dev->low_speed, 1);
    uhci_intr_qh.element_link_ptr = dma_phys32(&uhci_intr_td);
}

static void enumerate_external_hub(usb_device_t *hub_dev, int hub_idx) {
    if (!hub_dev || !hub_dev->active || !uhci_active) return;

    usb_hub_desc_t hdesc;
    for (unsigned int i = 0; i < sizeof(hdesc); i++) ((uint8_t *)&hdesc)[i] = 0U;

    usb_setup_pkt_t get_hub = {
        .bmRequestType = 0xA0U,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)(USB_DESC_HUB << 8),
        .wIndex = 0U,
        .wLength = (uint16_t)sizeof(hdesc)
    };
    if (uhci_control_transfer(hub_dev->address, hub_dev->low_speed, hub_dev->max_pkt0,
                                &get_hub, &hdesc, (uint16_t)sizeof(hdesc), 1) != 0) {
        return;
    }

    uint8_t nports = hdesc.bNbrPorts;
    if (nports > 8U) nports = 8U;
    hub_dev->is_hub = 1U;
    hub_dev->hub_ports = nports;

    for (uint8_t p = 1U; p <= nports; p++) {
        usb_setup_pkt_t pwr = {
            .bmRequestType = 0x23U,
            .bRequest = USB_REQ_SET_FEATURE,
            .wValue = HUB_PORT_FEAT_POWER,
            .wIndex = (uint16_t)p,
            .wLength = 0U
        };
        (void)uhci_control_transfer(hub_dev->address, hub_dev->low_speed, hub_dev->max_pkt0,
                                    &pwr, 0, 0U, 0);
    }
    for (int spin = 0; spin < 25000; spin++) io_pause();

    for (uint8_t p = 1U; p <= nports; p++) {
        uint8_t pstat[4] = {0U, 0U, 0U, 0U};
        usb_setup_pkt_t gstat = {
            .bmRequestType = 0xA3U,
            .bRequest = USB_REQ_GET_STATUS,
            .wValue = 0U,
            .wIndex = (uint16_t)p,
            .wLength = 4U
        };
        if (uhci_control_transfer(hub_dev->address, hub_dev->low_speed, hub_dev->max_pkt0,
                                    &gstat, pstat, 4U, 1) != 0) {
            continue;
        }
        uint16_t status = (uint16_t)pstat[0] | ((uint16_t)pstat[1] << 8);
        if ((status & HUB_PORT_STAT_CONNECTION) != 0U && device_count < USB_MAX_DEVICES) {
            usb_setup_pkt_t rst = {
                .bmRequestType = 0x23U,
                .bRequest = USB_REQ_SET_FEATURE,
                .wValue = HUB_PORT_FEAT_RESET,
                .wIndex = (uint16_t)p,
                .wLength = 0U
            };
            (void)uhci_control_transfer(hub_dev->address, hub_dev->low_speed, hub_dev->max_pkt0,
                                        &rst, 0, 0U, 0);
            for (int spin = 0; spin < 25000; spin++) io_pause();
            (void)hub_idx;
        }
    }
}

static void parse_config_and_configure(usb_device_t *dev, const uint8_t *buf, uint16_t total_len, int dev_idx) {
    if (!dev || !buf || total_len < sizeof(usb_config_desc_t)) return;
    const usb_config_desc_t *cfg = (const usb_config_desc_t *)buf;
    dev->config_value = cfg->bConfigurationValue ? cfg->bConfigurationValue : 1U;

    uint16_t limit = cfg->wTotalLength;
    if (limit > total_len) limit = total_len;

    uint8_t cur_iface = 0U;
    uint8_t cur_class = 0U;
    uint8_t cur_sub = 0U;
    uint8_t cur_proto = 0U;

    uint16_t pos = 0U;
    while (pos + 2U <= limit) {
        uint8_t blen = buf[pos];
        uint8_t dtype = buf[pos + 1U];
        if (blen < 2U || (uint16_t)(pos + blen) > limit) break;

        if (dtype == USB_DESC_INTERFACE && blen >= sizeof(usb_iface_desc_t)) {
            const usb_iface_desc_t *ifc = (const usb_iface_desc_t *)&buf[pos];
            cur_iface = ifc->bInterfaceNumber;
            cur_class = ifc->bInterfaceClass;
            cur_sub = ifc->bInterfaceSubClass;
            cur_proto = ifc->bInterfaceProtocol;
            if (cur_class == USB_CLASS_HID && cur_sub == USB_SUBCLASS_BOOT_HID &&
                (cur_proto == USB_PROTO_KEYBOARD || cur_proto == USB_PROTO_MOUSE)) {
                dev->hid_iface = cur_iface;
                dev->hid_proto = cur_proto;
            } else if (cur_class == USB_CLASS_MSC && cur_sub == USB_SUBCLASS_SCSI &&
                       cur_proto == USB_PROTO_BOT) {
                dev->msc_iface = cur_iface;
            } else if (cur_class == USB_CLASS_HUB) {
                dev->is_hub = 1U;
            }
        } else if (dtype == USB_DESC_ENDPOINT && blen >= sizeof(usb_endpoint_desc_t)) {
            const usb_endpoint_desc_t *epd = (const usb_endpoint_desc_t *)&buf[pos];
            uint8_t ep_addr = epd->bEndpointAddress;
            uint8_t attr = (uint8_t)(epd->bmAttributes & 0x03U);
            uint16_t mps = epd->wMaxPacketSize ? epd->wMaxPacketSize : 64U;

            record_endpoint_info(dev->address, ep_addr, attr, mps, epd->bInterval);

            if (attr == 0x03U && (ep_addr & 0x80U) != 0U &&
                cur_class == USB_CLASS_HID && dev->hid_ep_in == 0U) {
                dev->hid_ep_in = (uint8_t)(ep_addr & 0x0FU);
                dev->hid_ep_mps = mps;
                dev->hid_toggle = 0U;
            } else if (attr == 0x02U && cur_class == USB_CLASS_MSC && cur_proto == USB_PROTO_BOT) {
                if ((ep_addr & 0x80U) != 0U && dev->msc_ep_in == 0U) {
                    dev->msc_ep_in = (uint8_t)(ep_addr & 0x0FU);
                    dev->msc_ep_in_mps = mps;
                    dev->msc_toggle_in = 0U;
                } else if ((ep_addr & 0x80U) == 0U && dev->msc_ep_out == 0U) {
                    dev->msc_ep_out = (uint8_t)(ep_addr & 0x0FU);
                    dev->msc_ep_out_mps = mps;
                    dev->msc_toggle_out = 0U;
                }
            }
        }
        pos = (uint16_t)(pos + blen);
    }

    usb_setup_pkt_t set_cfg = {
        .bmRequestType = 0x00U,
        .bRequest = USB_REQ_SET_CONFIG,
        .wValue = (uint16_t)dev->config_value,
        .wIndex = 0U,
        .wLength = 0U
    };
    (void)uhci_control_transfer(dev->address, dev->low_speed, dev->max_pkt0, &set_cfg, 0, 0U, 0);

    if (dev->hid_ep_in != 0U) {
        arm_hid_interrupt_td(dev);
    }
    if (dev->msc_ep_in != 0U && dev->msc_ep_out != 0U) {
        msc_probe_device_commands(dev);
    }
    if (dev->is_hub || dev->dev_class == USB_CLASS_HUB) {
        enumerate_external_hub(dev, dev_idx);
    }
}

static int enumerate_uhci_port(uint8_t port_num, uint16_t port_sc) {
    if (device_count >= USB_MAX_DEVICES) return -1;

    uint8_t low_speed = ((port_sc & UHCI_PORTSC_LS_MASK) != 0U) ? 1U : 0U;
    uint8_t max_pkt0 = low_speed ? 8U : 64U;

    usb_device_desc_t dev_desc;
    for (unsigned int i = 0; i < sizeof(dev_desc); i++) {
        ((uint8_t *)&dev_desc)[i] = 0U;
    }

    usb_setup_pkt_t get_dev8 = {
        .bmRequestType = 0x80U,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)((USB_DESC_DEVICE << 8) | 0U),
        .wIndex = 0U,
        .wLength = 8U
    };
    if (uhci_control_transfer(0U, low_speed, max_pkt0, &get_dev8, &dev_desc, 8U, 1) != 0) {
        return -1;
    }
    if (dev_desc.bMaxPacketSize0 == 8U || dev_desc.bMaxPacketSize0 == 16U ||
        dev_desc.bMaxPacketSize0 == 32U || dev_desc.bMaxPacketSize0 == 64U) {
        max_pkt0 = dev_desc.bMaxPacketSize0;
    }

    uint8_t assigned_addr = next_usb_addr;
    next_usb_addr = (uint8_t)((next_usb_addr >= 127U) ? 1U : (next_usb_addr + 1U));

    usb_setup_pkt_t set_addr = {
        .bmRequestType = 0x00U,
        .bRequest = USB_REQ_SET_ADDRESS,
        .wValue = (uint16_t)assigned_addr,
        .wIndex = 0U,
        .wLength = 0U
    };
    if (uhci_control_transfer(0U, low_speed, max_pkt0, &set_addr, 0, 0U, 0) != 0) {
        return -1;
    }
    for (int spin = 0; spin < 20000; spin++) io_pause();

    usb_setup_pkt_t get_dev18 = {
        .bmRequestType = 0x80U,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)((USB_DESC_DEVICE << 8) | 0U),
        .wIndex = 0U,
        .wLength = (uint16_t)sizeof(dev_desc)
    };
    (void)uhci_control_transfer(assigned_addr, low_speed, max_pkt0, &get_dev18,
                                &dev_desc, (uint16_t)sizeof(dev_desc), 1);

    int dev_idx = device_count;
    usb_device_t *d = &devices[dev_idx];
    d->active = 1;
    d->address = assigned_addr;
    d->controller_idx = uhci_ctrl_idx;
    d->port = port_num;
    d->hub_dev_idx = 0U;
    d->low_speed = low_speed;
    d->max_pkt0 = max_pkt0;
    d->dev_class = dev_desc.bDeviceClass;
    d->subclass = dev_desc.bDeviceSubClass;
    d->protocol = dev_desc.bDeviceProtocol;
    d->vendor_id = dev_desc.idVendor;
    d->product_id = dev_desc.idProduct;
    d->config_value = 0U;
    d->is_hub = (dev_desc.bDeviceClass == USB_CLASS_HUB) ? 1U : 0U;
    d->hub_ports = 0U;
    d->hid_iface = 0U;
    d->hid_proto = 0U;
    d->hid_ep_in = 0U;
    d->hid_ep_mps = 0U;
    d->hid_toggle = 0U;
    d->msc_iface = 0U;
    d->msc_ep_in = 0U;
    d->msc_ep_in_mps = 0U;
    d->msc_toggle_in = 0U;
    d->msc_ep_out = 0U;
    d->msc_ep_out_mps = 0U;
    d->msc_toggle_out = 0U;
    d->msc_block_count = 0ULL;
    d->msc_block_size = 512U;
    d->msc_sense_key = 0U;
    d->msc_asc = 0U;
    d->msc_ascq = 0U;
    device_count++;

    record_endpoint_info(assigned_addr, 0x00U, 0x00U, max_pkt0, 0U);

    uint8_t cfg_buf[128];
    usb_setup_pkt_t get_cfg = {
        .bmRequestType = 0x80U,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)((USB_DESC_CONFIG << 8) | 0U),
        .wIndex = 0U,
        .wLength = (uint16_t)sizeof(cfg_buf)
    };
    if (uhci_control_transfer(assigned_addr, low_speed, max_pkt0, &get_cfg,
                                cfg_buf, (uint16_t)sizeof(cfg_buf), 1) == 0) {
        parse_config_and_configure(d, cfg_buf, (uint16_t)sizeof(cfg_buf), dev_idx);
    }

    terminal_print("[USB] Enumerated USB device");
    if (d->hid_proto == USB_PROTO_KEYBOARD) {
        terminal_print(" (HID Boot Keyboard)");
    } else if (d->hid_proto == USB_PROTO_MOUSE) {
        terminal_print(" (HID Boot Mouse)");
    } else if (d->msc_ep_in != 0U && d->msc_ep_out != 0U) {
        terminal_print(" (Mass Storage BOT)");
    } else if (d->is_hub) {
        terminal_print(" (USB Hub)");
    }
    terminal_print("\n");
    return 0;
}

static void uhci_reset_and_probe_port(uint16_t port_reg, uint8_t port_num) {
    uint16_t sc = inw(port_reg);
    if (sc & UHCI_PORTSC_CCS) {
        outw(port_reg, (uint16_t)(sc | UHCI_PORTSC_RESET));
        for (int spin = 0; spin < UHCI_RESET_SPINS; spin++) {
            io_pause();
        }
        sc = inw(port_reg);
        outw(port_reg, (uint16_t)(sc & (uint16_t)~UHCI_PORTSC_RESET));
        for (int spin = 0; spin < UHCI_PORT_SETTLE_SPINS; spin++) {
            io_pause();
        }
        sc = inw(port_reg);
        outw(port_reg, (uint16_t)(sc | UHCI_PORTSC_PE | UHCI_PORTSC_CSC | UHCI_PORTSC_PEC));
        for (int spin = 0; spin < 5000; spin++) io_pause();
        sc = inw(port_reg);
        if (sc & UHCI_PORTSC_PE) {
            (void)enumerate_uhci_port(port_num, sc);
        }
    }
}

static void uhci_init_schedules(void) {
    uint32_t ctrl_qh_phys = dma_phys32(&uhci_ctrl_qh);
    uint32_t intr_qh_phys = dma_phys32(&uhci_intr_qh);

    uhci_ctrl_qh.head_link_ptr = UHCI_PTR_TERMINATE;
    uhci_ctrl_qh.element_link_ptr = UHCI_PTR_TERMINATE;
    uhci_ctrl_qh.reserved[0] = 0U;
    uhci_ctrl_qh.reserved[1] = 0U;

    uhci_intr_qh.head_link_ptr = (ctrl_qh_phys != 0U) ? (ctrl_qh_phys | UHCI_PTR_QH) : UHCI_PTR_TERMINATE;
    uhci_intr_qh.element_link_ptr = UHCI_PTR_TERMINATE;
    uhci_intr_qh.reserved[0] = 0U;
    uhci_intr_qh.reserved[1] = 0U;

    uint32_t frame_head = (intr_qh_phys != 0U)
        ? (intr_qh_phys | UHCI_PTR_QH)
        : ((ctrl_qh_phys != 0U) ? (ctrl_qh_phys | UHCI_PTR_QH) : UHCI_PTR_TERMINATE);

    for (unsigned int i = 0; i < UHCI_FRAME_COUNT; i++) {
        uhci_frame_list[i] = frame_head;
    }
}

static int uhci_init_controller(const usb_controller_t *ctrl, uint8_t ctrl_index) {
    if (!ctrl || ctrl->is_mmio || (ctrl->bar0 & PCI_BAR_IO_BIT) == 0U) return -1;
    uint16_t io_base = (uint16_t)(ctrl->bar0 & PCI_IO_BASE_MASK);
    if (io_base == 0U) return -1;
    if (dma_phys32(uhci_frame_list) == 0U || dma_phys32(&uhci_ctrl_qh) == 0U) return -1;

    pci_write_config(ctrl->bus, ctrl->slot, ctrl->func, PCI_REG_LEGSUP, 0x8F00U);

    outw((uint16_t)(io_base + UHCI_REG_USBCMD), UHCI_CMD_HCRESET);
    for (int spin = 0; spin < UHCI_RESET_SPINS; spin++) {
        if ((inw((uint16_t)(io_base + UHCI_REG_USBCMD)) & UHCI_CMD_HCRESET) == 0U) break;
        io_pause();
    }

    outw((uint16_t)(io_base + UHCI_REG_USBINTR), 0U);
    outw((uint16_t)(io_base + UHCI_REG_FRNUM), 0U);

    uhci_io_base = io_base;
    uhci_ctrl_idx = ctrl_index;
    uhci_active = 1;
    uhci_init_schedules();

    outl((uint16_t)(io_base + UHCI_REG_FRBASEADD), dma_phys32(uhci_frame_list));
    outw((uint16_t)(io_base + UHCI_REG_USBCMD),
         (uint16_t)(UHCI_CMD_RS | UHCI_CMD_CF | UHCI_CMD_MAXP));

    prev_port1_sc = inw((uint16_t)(io_base + UHCI_REG_PORTSC1));
    prev_port2_sc = inw((uint16_t)(io_base + UHCI_REG_PORTSC2));

    uhci_reset_and_probe_port((uint16_t)(io_base + UHCI_REG_PORTSC1), 1U);
    uhci_reset_and_probe_port((uint16_t)(io_base + UHCI_REG_PORTSC2), 2U);

    terminal_print("[USB] UHCI QH/TD engine active.\n");
    return 0;
}

static int ehci_init_controller(usb_controller_t *ctrl) {
    if (!ctrl || !ctrl->is_mmio || ctrl->bar0 == 0ULL) return -1;
    uintptr_t bar_phys = (uintptr_t)(ctrl->bar0 & ~0xFULL);
    if (bar_phys == 0U || bar_phys > 0xFFFFFFFFULL) return -1;

    volatile uint8_t *cap = (volatile uint8_t *)bar_phys;
    uint8_t caplen = cap[EHCI_CAP_CAPLENGTH];
    if (caplen == 0U || caplen > 0x80U) caplen = 0x20U;

    uint32_t hcsparams = mmio_read32(cap, EHCI_CAP_HCSPARAMS);
    uint8_t nports = (uint8_t)(hcsparams & 0x0FU);
    if (nports > 15U) nports = 15U;
    ctrl->num_ports = nports;

    volatile uint32_t *op = (volatile uint32_t *)(bar_phys + caplen);
    mmio_write32(op, EHCI_OP_USBCMD, EHCI_CMD_HCRESET);
    for (int spin = 0; spin < UHCI_RESET_SPINS; spin++) {
        if ((mmio_read32(op, EHCI_OP_USBCMD) & EHCI_CMD_HCRESET) == 0U) break;
        io_pause();
    }

    if (dma_phys32(ehci_periodic_list) != 0U) {
        for (unsigned int i = 0; i < UHCI_FRAME_COUNT; i++) {
            ehci_periodic_list[i] = UHCI_PTR_TERMINATE;
        }
        mmio_write32(op, EHCI_OP_PERIODICLISTBASE, dma_phys32(ehci_periodic_list));
    }
    mmio_write32(op, EHCI_OP_FRINDEX, 0U);
    mmio_write32(op, EHCI_OP_USBINTR, 0U);
    mmio_write32(op, EHCI_OP_USBCMD, EHCI_CMD_RUN | EHCI_CMD_PERIODIC_EN | EHCI_CMD_ASYNC_EN);
    mmio_write32(op, EHCI_OP_CONFIGFLAG, 1U);

    for (uint8_t p = 0U; p < nports; p++) {
        uint32_t poff = EHCI_OP_PORTSC_BASE + ((uint32_t)p * 4U);
        uint32_t psc = mmio_read32(op, poff);
        mmio_write32(op, poff, psc | EHCI_PORTSC_PP);
    }

    ehci_cap_base = cap;
    ehci_op_base = op;
    ehci_num_ports = nports;
    ehci_active = 1;

    terminal_print("[USB] EHCI (USB 2.0) controller initialized.\n");
    return 0;
}

static int xhci_init_controller(usb_controller_t *ctrl) {
    if (!ctrl || !ctrl->is_mmio || ctrl->bar0 == 0ULL) return -1;
    uintptr_t bar_phys = (uintptr_t)(ctrl->bar0 & ~0xFULL);
    if (bar_phys == 0U || bar_phys > 0xFFFFFFFFULL) return -1;

    volatile uint8_t *cap = (volatile uint8_t *)bar_phys;
    uint8_t caplen = cap[XHCI_CAP_CAPLENGTH];
    if (caplen == 0U || caplen > 0x80U) caplen = 0x20U;

    uint32_t hcs1 = mmio_read32(cap, XHCI_CAP_HCSPARAMS1);
    uint8_t max_ports = (uint8_t)((hcs1 >> 24) & 0xFFU);
    if (max_ports > 32U) max_ports = 32U;
    ctrl->num_ports = max_ports;

    volatile uint32_t *op = (volatile uint32_t *)(bar_phys + caplen);
    mmio_write32(op, XHCI_OP_USBCMD, XHCI_CMD_HCRESET);
    for (int spin = 0; spin < UHCI_RESET_SPINS; spin++) {
        if ((mmio_read32(op, XHCI_OP_USBCMD) & XHCI_CMD_HCRESET) == 0U) break;
        io_pause();
    }
    mmio_write32(op, XHCI_OP_USBCMD, XHCI_CMD_RUN);

    xhci_cap_base = cap;
    xhci_op_base = op;
    xhci_num_ports = max_ports;
    xhci_active = 1;

    terminal_print("[USB] xHCI (USB 3.x) controller initialized.\n");
    return 0;
}

static void scan_usb_controllers(void) {
    controller_count = 0;
    for (int i = 0; i < USB_MAX_CONTROLLERS; i++) {
        controllers[i].active = 0;
    }

    for (unsigned int bus = 0; bus < PCI_BUS_SCAN_MAX; bus++) {
        for (unsigned int slot = 0; slot < PCI_SLOT_SCAN_MAX; slot++) {
            uint32_t id0 = pci_read_config((uint8_t)bus, (uint8_t)slot, 0, PCI_REG_VENDOR_DEVICE);
            if ((id0 & 0xFFFFU) == 0xFFFFU) continue;

            uint32_t hdr_reg = pci_read_config((uint8_t)bus, (uint8_t)slot, 0, PCI_REG_HEADER_TYPE);
            uint8_t hdr_type = (uint8_t)((hdr_reg >> 16) & 0xFFU);
            unsigned int funcs = (hdr_type & 0x80U) ? PCI_FUNC_SCAN_MAX : 1U;

            for (unsigned int func = 0; func < funcs; func++) {
                uint32_t id = (func == 0)
                    ? id0
                    : pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_REG_VENDOR_DEVICE);
                uint16_t vid = (uint16_t)(id & 0xFFFFU);
                uint16_t did = (uint16_t)((id >> 16) & 0xFFFFU);
                if (vid == 0xFFFFU || vid == 0x0000U) continue;

                uint32_t cls_rev = pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_REG_CLASS_REV);
                uint8_t base_cls = (uint8_t)((cls_rev >> 24) & 0xFFU);
                uint8_t sub_cls = (uint8_t)((cls_rev >> 16) & 0xFFU);
                uint8_t prog_if = (uint8_t)((cls_rev >> 8) & 0xFFU);

                if (base_cls == PCI_CLASS_SERIAL_BUS && sub_cls == PCI_SUBCLASS_USB) {
                    if (controller_count >= USB_MAX_CONTROLLERS) return;
                    uint32_t bar0_lo = pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_REG_BAR0);
                    uint32_t cmd = pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_REG_COMMAND);
                    int is_mmio = ((bar0_lo & PCI_BAR_IO_BIT) == 0U) ? 1 : 0;
                    uint64_t full_bar0 = (uint64_t)bar0_lo;
                    if (is_mmio && (bar0_lo & PCI_BAR_MEM_TYPE_MASK) == PCI_BAR_MEM_64BIT) {
                        uint32_t bar0_hi = pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_REG_BAR1);
                        full_bar0 |= ((uint64_t)bar0_hi << 32);
                    }
                    uint32_t enable_bits = is_mmio
                        ? (PCI_CMD_MEM_SPACE | PCI_CMD_BUS_MASTER)
                        : (PCI_CMD_IO_SPACE | PCI_CMD_BUS_MASTER);
                    pci_write_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_REG_COMMAND, cmd | enable_bits);

                    uint8_t cur_idx = (uint8_t)controller_count;
                    usb_controller_t *c = &controllers[controller_count];
                    c->active = 1;
                    c->bus = (uint8_t)bus;
                    c->slot = (uint8_t)slot;
                    c->func = (uint8_t)func;
                    c->vendor_id = vid;
                    c->device_id = did;
                    c->prog_if = prog_if;
                    c->hc_type = classify_hc(prog_if);
                    c->bar0 = full_bar0;
                    c->is_mmio = is_mmio;
                    c->num_ports = 0U;

                    terminal_print("[USB] Discovered ");
                    terminal_print(hc_type_name(c->hc_type));
                    terminal_print("\n");

                    if (!uhci_active && c->hc_type == USB_HC_UHCI) {
                        (void)uhci_init_controller(c, cur_idx);
                    } else if (!ehci_active && c->hc_type == USB_HC_EHCI) {
                        (void)ehci_init_controller(c);
                    } else if (!xhci_active && c->hc_type == USB_HC_XHCI) {
                        (void)xhci_init_controller(c);
                    }

                    controller_count++;
                }
            }
        }
    }
}

static volatile uint8_t  last_hid_modifiers = 0;
static volatile uint8_t  last_hid_keycode = 0;
static volatile int32_t  last_mouse_dx = 0;
static volatile int32_t  last_mouse_dy = 0;
static volatile uint8_t  last_mouse_buttons = 0;
static volatile uint32_t hid_interrupt_packets = 0;

void usb_hid_feed_keyboard_report(uint8_t modifiers, uint8_t keycode) {
    last_hid_modifiers = modifiers;
    if (keycode != 0 && keycode != prev_hid_key) {
        last_hid_keycode = keycode;
    }
    prev_hid_key = keycode;
}

void usb_hid_feed_mouse_report(uint8_t buttons, int8_t dx, int8_t dy) {
    if ((int)dx != 0 || (int)dy != 0 || buttons != prev_mouse_buttons) {
        last_mouse_dx += (int32_t)dx;
        last_mouse_dy += (int32_t)dy;
        last_mouse_buttons = buttons;
        prev_mouse_buttons = buttons;
    }
}

static void uhci_process_hid_interrupt(void) {
    usb_device_t *hid_dev = 0;
    for (int i = 0; i < device_count; i++) {
        if (devices[i].active && devices[i].hid_ep_in != 0U) {
            hid_dev = &devices[i];
            break;
        }
    }
    if (!hid_dev) return;

    uint32_t cs = uhci_intr_td.ctrl_sts;
    if ((cs & UHCI_TD_CTRL_ACTIVE) != 0U) return;

    if ((cs & UHCI_TD_CTRL_ERR_MASK) == 0U) {
        hid_interrupt_packets++;
        if (hid_dev->hid_proto == USB_PROTO_KEYBOARD) {
            usb_hid_feed_keyboard_report(uhci_intr_dma[0], uhci_intr_dma[2]);
        } else if (hid_dev->hid_proto == USB_PROTO_MOUSE) {
            usb_hid_feed_mouse_report(uhci_intr_dma[0], (int8_t)uhci_intr_dma[1], (int8_t)uhci_intr_dma[2]);
        }
        hid_dev->hid_toggle ^= 1U;
    }

    arm_hid_interrupt_td(hid_dev);
}

static void ehci_poll_ports(void) {
    if (!ehci_active || !ehci_op_base) return;
    for (uint8_t p = 0U; p < ehci_num_ports; p++) {
        uint32_t poff = EHCI_OP_PORTSC_BASE + ((uint32_t)p * 4U);
        uint32_t sc = mmio_read32(ehci_op_base, poff);
        if (sc & (EHCI_PORTSC_CSC | EHCI_PORTSC_PEC)) {
            mmio_write32(ehci_op_base, poff, (sc & ~EHCI_PORTSC_PE) | EHCI_PORTSC_CSC | EHCI_PORTSC_PEC);
        }
    }
}

static void xhci_poll_ports(void) {
    if (!xhci_active || !xhci_op_base) return;
    for (uint8_t p = 0U; p < xhci_num_ports; p++) {
        uint32_t poff = XHCI_OP_PORTSC_BASE + ((uint32_t)p * 0x10U);
        uint32_t sc = mmio_read32(xhci_op_base, poff);
        if (sc & XHCI_PORTSC_CSC) {
            mmio_write32(xhci_op_base, poff, (sc & ~XHCI_PORTSC_PED) | XHCI_PORTSC_CSC);
        }
    }
}

void usb_init(void) {
    device_count = 0;
    endpoint_count = 0;
    next_usb_addr = 1U;
    uhci_active = 0;
    uhci_io_base = 0;
    ehci_active = 0;
    ehci_cap_base = 0;
    ehci_op_base = 0;
    xhci_active = 0;
    xhci_cap_base = 0;
    xhci_op_base = 0;

    for (int i = 0; i < USB_MAX_DEVICES; i++) {
        devices[i].active = 0;
    }
    for (int i = 0; i < USB_MAX_ENDPOINTS; i++) {
        endpoints[i].active = 0;
    }

    prev_hid_key = 0;
    prev_mouse_buttons = 0;
    last_hid_modifiers = 0;
    last_hid_keycode = 0;
    last_mouse_dx = 0;
    last_mouse_dy = 0;
    last_mouse_buttons = 0;
    hid_interrupt_packets = 0;

    scan_usb_controllers();

    if (controller_count == 0) {
        terminal_print("[USB] No USB PCI host controller found.\n");
    }
}

void usb_poll(void) {
    if (ehci_active) {
        ehci_poll_ports();
    }
    if (xhci_active) {
        xhci_poll_ports();
    }

    if (!uhci_active || uhci_io_base == 0U) return;

    uint16_t sts = inw((uint16_t)(uhci_io_base + UHCI_REG_USBSTS));
    if (sts != 0U) {
        outw((uint16_t)(uhci_io_base + UHCI_REG_USBSTS), sts);
    }

    uint16_t p1 = inw((uint16_t)(uhci_io_base + UHCI_REG_PORTSC1));
    if (p1 != prev_port1_sc) {
        prev_port1_sc = p1;
        if (p1 & (UHCI_PORTSC_CSC | UHCI_PORTSC_PEC)) {
            outw((uint16_t)(uhci_io_base + UHCI_REG_PORTSC1),
                 (uint16_t)(p1 | UHCI_PORTSC_CSC | UHCI_PORTSC_PEC));
        }
        if (p1 & UHCI_PORTSC_CCS) {
            uhci_reset_and_probe_port((uint16_t)(uhci_io_base + UHCI_REG_PORTSC1), 1U);
        }
    }

    uint16_t p2 = inw((uint16_t)(uhci_io_base + UHCI_REG_PORTSC2));
    if (p2 != prev_port2_sc) {
        prev_port2_sc = p2;
        if (p2 & (UHCI_PORTSC_CSC | UHCI_PORTSC_PEC)) {
            outw((uint16_t)(uhci_io_base + UHCI_REG_PORTSC2),
                 (uint16_t)(p2 | UHCI_PORTSC_CSC | UHCI_PORTSC_PEC));
        }
        if (p2 & UHCI_PORTSC_CCS) {
            uhci_reset_and_probe_port((uint16_t)(uhci_io_base + UHCI_REG_PORTSC2), 2U);
        }
    }

    uhci_process_hid_interrupt();
}

int usb_get_controller_count(void) {
    return controller_count;
}

const usb_controller_t *usb_get_controller(int index) {
    if (index < 0 || index >= controller_count) return 0;
    return &controllers[index];
}

int usb_get_device_count(void) {
    return device_count;
}

const usb_device_t *usb_get_device(int index) {
    if (index < 0 || index >= device_count) return 0;
    return &devices[index];
}

int usb_get_endpoint_count(void) {
    return endpoint_count;
}

const usb_endpoint_info_t *usb_get_endpoint(int index) {
    if (index < 0 || index >= endpoint_count) return 0;
    return &endpoints[index];
}

void usb_controller_init(void) {
    usb_init();
}
