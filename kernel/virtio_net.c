#include <stdint.h>
#include "../include/net.h"
#include "../include/terminal.h"

#define VIRTIO_PCI_HOST_FEATURES  0x00U
#define VIRTIO_PCI_GUEST_FEATURES 0x04U
#define VIRTIO_PCI_QUEUE_PFN      0x08U
#define VIRTIO_PCI_QUEUE_SIZE     0x0CU
#define VIRTIO_PCI_QUEUE_SEL      0x0EU
#define VIRTIO_PCI_QUEUE_NOTIFY   0x10U
#define VIRTIO_PCI_STATUS         0x12U
#define VIRTIO_PCI_ISR            0x13U
#define VIRTIO_PCI_NET_MAC_BASE   0x14U

#define VIRTIO_PCI_VENDOR_ID      0x1AF4U
#define VIRTIO_PCI_NET_DEV_LEGACY 0x1000U
#define VIRTIO_PCI_NET_DEV_MODERN 0x1041U

#define PCI_BUS_MAX               256U
#define PCI_SLOT_MAX              32U
#define PCI_FUNC_MAX              8U
#define PCI_CFG_VENDOR_DEVICE     0x00U
#define PCI_CFG_COMMAND           0x04U
#define PCI_CFG_HEADER_TYPE       0x0EU
#define PCI_CFG_BAR0              0x10U
#define PCI_CMD_IO_SPACE          0x0001U
#define PCI_CMD_BUS_MASTER        0x0004U
#define PCI_BAR_IO_MASK           0x0001U
#define PCI_BAR_IO_ADDR_MASK      0xFFFCU

#define VIRTIO_STATUS_ACK         1U
#define VIRTIO_STATUS_DRIVER      2U
#define VIRTIO_STATUS_DRIVER_OK   4U

#define VRING_DESC_F_NEXT         1U
#define VRING_DESC_F_WRITE        2U

#define VRING_ALIGN_BYTES         4096U
#define VRING_MAX_ENTRIES         256U
#define VRING_RX_PAIRS            16U
#define VRING_MAX_FRAME_BYTES     1536U
#define VRING_MEM_BYTES           16384U

#define RX_QUEUE_IDX              0U
#define TX_QUEUE_IDX              1U
#define TX_HDR_DESC_IDX           0U
#define TX_BUF_DESC_IDX           1U
#define TX_SPIN_LIMIT             100000

struct virtio_net_hdr {
    uint8_t flags;
    uint8_t gso_type;
    uint16_t gso_size;
    uint16_t hdr_len;
    uint16_t csum_start;
    uint16_t csum_offset;
} __attribute__((packed));

struct vring_desc {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} __attribute__((packed));

struct vring_avail_hdr {
    volatile uint16_t flags;
    volatile uint16_t idx;
} __attribute__((packed));

struct vring_used_elem {
    uint32_t id;
    uint32_t len;
} __attribute__((packed));

struct vring_used_hdr {
    volatile uint16_t flags;
    volatile uint16_t idx;
} __attribute__((packed));

__attribute__((aligned(VRING_ALIGN_BYTES))) static uint8_t rx_ring_mem[VRING_MEM_BYTES];
__attribute__((aligned(VRING_ALIGN_BYTES))) static uint8_t tx_ring_mem[VRING_MEM_BYTES];

static uint16_t rx_qsz = 0;
static uint16_t tx_qsz = 0;

static struct virtio_net_hdr rx_hdrs[VRING_RX_PAIRS];
static uint8_t rx_bufs[VRING_RX_PAIRS][VRING_MAX_FRAME_BYTES];
static volatile uint16_t rx_last_used = 0;

static struct virtio_net_hdr tx_hdr;
static uint8_t tx_buf[VRING_MAX_FRAME_BYTES];
static volatile uint16_t tx_last_used = 0;

static uint16_t virtio_io_base = 0;
static int virtio_ready = 0;
static uint8_t dev_mac[6] = {0, 0, 0, 0, 0, 0};

extern unsigned int pci_read_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset);
extern void pci_write_config(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset, unsigned int value);

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline void outw(uint16_t port, uint16_t val) {
    __asm__ __volatile__("outw %0, %1" : : "a"(val), "Nd"(port));
}

static inline void outl(uint16_t port, uint32_t val) {
    __asm__ __volatile__("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline uint16_t inw(uint16_t port) {
    uint16_t ret;
    __asm__ __volatile__("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline uint32_t inl(uint16_t port) {
    uint32_t ret;
    __asm__ __volatile__("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void mem_barrier(void) {
    __asm__ __volatile__("mfence" : : : "memory");
}

static uint64_t align_up_u64(uint64_t val, uint64_t align) {
    return (val + (align - 1ULL)) & ~(align - 1ULL);
}

static struct vring_desc *ring_desc(uint8_t *base) {
    return (struct vring_desc *)base;
}

static struct vring_avail_hdr *ring_avail_hdr(uint8_t *base, uint16_t qsz) {
    return (struct vring_avail_hdr *)(base + (sizeof(struct vring_desc) * qsz));
}

static volatile uint16_t *ring_avail_ring(uint8_t *base, uint16_t qsz) {
    uint8_t *p = base + (sizeof(struct vring_desc) * qsz) + sizeof(struct vring_avail_hdr);
    return (volatile uint16_t *)p;
}

static uint8_t *ring_used_base(uint8_t *base, uint16_t qsz) {
    uint64_t end_avail = (uint64_t)(uintptr_t)(base + (sizeof(struct vring_desc) * qsz) +
                                              sizeof(struct vring_avail_hdr) +
                                              (sizeof(uint16_t) * qsz));
    return (uint8_t *)(uintptr_t)align_up_u64(end_avail, VRING_ALIGN_BYTES);
}

static volatile struct vring_used_hdr *ring_used_hdr(uint8_t *base, uint16_t qsz) {
    return (volatile struct vring_used_hdr *)ring_used_base(base, qsz);
}

static volatile struct vring_used_elem *ring_used_ring(uint8_t *base, uint16_t qsz) {
    return (volatile struct vring_used_elem *)(ring_used_base(base, qsz) + sizeof(struct vring_used_hdr));
}

void virtio_net_get_mac(uint8_t out_mac[6]) {
    if (!out_mac) return;
    for (int i = 0; i < 6; i++) out_mac[i] = dev_mac[i];
}

static uint16_t probe_virtio_net_io_base(void) {
    for (unsigned int bus = 0; bus < PCI_BUS_MAX; bus++) {
        for (unsigned int slot = 0; slot < PCI_SLOT_MAX; slot++) {
            uint32_t id0 = pci_read_config((uint8_t)bus, (uint8_t)slot, 0, PCI_CFG_VENDOR_DEVICE);
            uint16_t vendor0 = (uint16_t)(id0 & 0xFFFFU);
            if (vendor0 == 0xFFFFU) continue;

            uint32_t hdr_type_reg = pci_read_config((uint8_t)bus, (uint8_t)slot, 0, PCI_CFG_HEADER_TYPE);
            uint8_t hdr_type = (uint8_t)((hdr_type_reg >> 16) & 0xFFU);
            unsigned int max_funcs = (hdr_type & 0x80U) ? PCI_FUNC_MAX : 1U;

            for (unsigned int func = 0; func < max_funcs; func++) {
                uint32_t id = (func == 0)
                    ? id0
                    : pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_CFG_VENDOR_DEVICE);
                uint16_t vendor = (uint16_t)(id & 0xFFFFU);
                uint16_t device = (uint16_t)((id >> 16) & 0xFFFFU);
                if (vendor != VIRTIO_PCI_VENDOR_ID) continue;
                if (device != VIRTIO_PCI_NET_DEV_LEGACY && device != VIRTIO_PCI_NET_DEV_MODERN) continue;

                uint32_t bar0 = pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_CFG_BAR0);
                if ((bar0 & PCI_BAR_IO_MASK) == 0U) continue;

                uint32_t cmd = pci_read_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_CFG_COMMAND);
                pci_write_config((uint8_t)bus, (uint8_t)slot, (uint8_t)func, PCI_CFG_COMMAND,
                                 cmd | PCI_CMD_IO_SPACE | PCI_CMD_BUS_MASTER);
                return (uint16_t)(bar0 & PCI_BAR_IO_ADDR_MASK);
            }
        }
    }
    return 0;
}

static void setup_rx_queue(void) {
    outw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_SEL), RX_QUEUE_IDX);
    uint16_t qsz = inw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_SIZE));
    if (qsz == 0) {
        terminal_print("[VirtIO-NET] RX qsz is 0!\n");
        rx_qsz = 0;
        return;
    }
    if (qsz > VRING_MAX_ENTRIES) qsz = VRING_MAX_ENTRIES;
    rx_qsz = qsz;

    for (unsigned int i = 0; i < sizeof(rx_ring_mem); i++) rx_ring_mem[i] = 0;

    struct vring_desc *desc = ring_desc(rx_ring_mem);
    struct vring_avail_hdr *avail = ring_avail_hdr(rx_ring_mem, rx_qsz);
    volatile uint16_t *avail_ring = ring_avail_ring(rx_ring_mem, rx_qsz);
    rx_last_used = 0;

    uint16_t pairs = VRING_RX_PAIRS;
    if ((uint16_t)(pairs * 2U) > rx_qsz) pairs = (uint16_t)(rx_qsz / 2U);

    for (uint16_t i = 0; i < pairs; i++) {
        uint16_t hdr_d = (uint16_t)(i * 2U);
        uint16_t buf_d = (uint16_t)(i * 2U + 1U);

        desc[hdr_d].addr = (uint64_t)(uintptr_t)&rx_hdrs[i];
        desc[hdr_d].len = sizeof(struct virtio_net_hdr);
        desc[hdr_d].flags = (uint16_t)(VRING_DESC_F_WRITE | VRING_DESC_F_NEXT);
        desc[hdr_d].next = buf_d;

        desc[buf_d].addr = (uint64_t)(uintptr_t)rx_bufs[i];
        desc[buf_d].len = VRING_MAX_FRAME_BYTES;
        desc[buf_d].flags = VRING_DESC_F_WRITE;
        desc[buf_d].next = 0;

        avail_ring[i] = hdr_d;
        avail->idx++;
    }

    mem_barrier();
    outl((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_PFN),
         (uint32_t)(((uint64_t)(uintptr_t)rx_ring_mem) >> 12));
    outw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_NOTIFY), RX_QUEUE_IDX);
}

static void setup_tx_queue(void) {
    outw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_SEL), TX_QUEUE_IDX);
    uint16_t qsz = inw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_SIZE));
    if (qsz == 0) {
        terminal_print("[VirtIO-NET] TX qsz is 0!\n");
        tx_qsz = 0;
        return;
    }
    if (qsz > VRING_MAX_ENTRIES) qsz = VRING_MAX_ENTRIES;
    tx_qsz = qsz;

    for (unsigned int i = 0; i < sizeof(tx_ring_mem); i++) tx_ring_mem[i] = 0;

    struct vring_desc *desc = ring_desc(tx_ring_mem);
    tx_last_used = 0;

    desc[TX_HDR_DESC_IDX].addr = (uint64_t)(uintptr_t)&tx_hdr;
    desc[TX_HDR_DESC_IDX].len = sizeof(struct virtio_net_hdr);
    desc[TX_HDR_DESC_IDX].flags = VRING_DESC_F_NEXT;
    desc[TX_HDR_DESC_IDX].next = TX_BUF_DESC_IDX;

    desc[TX_BUF_DESC_IDX].addr = (uint64_t)(uintptr_t)tx_buf;
    desc[TX_BUF_DESC_IDX].len = 0;
    desc[TX_BUF_DESC_IDX].flags = 0;
    desc[TX_BUF_DESC_IDX].next = 0;

    mem_barrier();
    outl((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_PFN),
         (uint32_t)(((uint64_t)(uintptr_t)tx_ring_mem) >> 12));
}

void virtio_net_driver_init(void) {
    terminal_print("[VirtIO-NET] Probing PCI bus for VirtIO network controller...\n");

    virtio_io_base = probe_virtio_net_io_base();
    virtio_ready = 0;

    if (!virtio_io_base) {
        terminal_print("[VirtIO-NET] No VirtIO PCI device detected.\n");
        return;
    }
    terminal_print("[VirtIO-NET] Found IO base & configured RX/TX rings.\n");

    outb((uint16_t)(virtio_io_base + VIRTIO_PCI_STATUS), 0);
    outb((uint16_t)(virtio_io_base + VIRTIO_PCI_STATUS), (uint8_t)VIRTIO_STATUS_ACK);
    outb((uint16_t)(virtio_io_base + VIRTIO_PCI_STATUS), (uint8_t)(VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER));

    (void)inl((uint16_t)(virtio_io_base + VIRTIO_PCI_HOST_FEATURES));
    outl((uint16_t)(virtio_io_base + VIRTIO_PCI_GUEST_FEATURES), 0);

    for (int i = 0; i < 6; i++) {
        dev_mac[i] = inb((uint16_t)(virtio_io_base + VIRTIO_PCI_NET_MAC_BASE + (uint16_t)i));
    }

    setup_rx_queue();
    setup_tx_queue();

    if (rx_qsz == 0 || tx_qsz == 0) {
        terminal_print("[VirtIO-NET] Failed to initialize RX/TX queues.\n");
        return;
    }

    outb((uint16_t)(virtio_io_base + VIRTIO_PCI_STATUS),
         (uint8_t)(VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_DRIVER_OK));

    outw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_NOTIFY), RX_QUEUE_IDX);
    mem_barrier();
    virtio_ready = 1;
    terminal_print("[VirtIO-NET] RX/TX split virtqueues active.\n");
}

void virtio_net_poll(void) {
    if (!virtio_ready || rx_qsz == 0) return;

    (void)inb((uint16_t)(virtio_io_base + VIRTIO_PCI_ISR));
    mem_barrier();

    struct vring_desc *desc = ring_desc(rx_ring_mem);
    struct vring_avail_hdr *avail = ring_avail_hdr(rx_ring_mem, rx_qsz);
    volatile uint16_t *avail_ring = ring_avail_ring(rx_ring_mem, rx_qsz);
    volatile struct vring_used_hdr *used = ring_used_hdr(rx_ring_mem, rx_qsz);
    volatile struct vring_used_elem *used_ring = ring_used_ring(rx_ring_mem, rx_qsz);

    uint16_t cur_used = used->idx;
    if (cur_used != rx_last_used) terminal_print("[VirtIO-NET] used->idx advanced.\n");
    while (rx_last_used != cur_used) {
        struct vring_used_elem elem;
        elem.id = used_ring[rx_last_used % rx_qsz].id;
        elem.len = used_ring[rx_last_used % rx_qsz].len;
        mem_barrier();

        uint16_t hdr_d = (uint16_t)(elem.id & ~1U);
        uint16_t buf_d = (uint16_t)(hdr_d + 1U);
        uint16_t pair_idx = (uint16_t)(hdr_d / 2U);

        terminal_print("[RX] frame in used ring.\n");
        int frame_len = (int)elem.len - (int)sizeof(struct virtio_net_hdr);
        if (frame_len > 0 && frame_len <= (int)VRING_MAX_FRAME_BYTES && pair_idx < VRING_RX_PAIRS) {
            net_handle_packet(rx_bufs[pair_idx], frame_len);
        }

        desc[buf_d].len = VRING_MAX_FRAME_BYTES;
        uint16_t avail_slot = (uint16_t)(avail->idx % rx_qsz);
        avail_ring[avail_slot] = hdr_d;
        mem_barrier();
        avail->idx++;
        rx_last_used++;
        outw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_NOTIFY), RX_QUEUE_IDX);
        mem_barrier();
        cur_used = used->idx;
    }
}

void virtio_net_send_packet(void *packet_data, int length) {
    if (!virtio_ready || tx_qsz == 0 || !packet_data || length <= 0 || length > (int)VRING_MAX_FRAME_BYTES) return;

    struct vring_desc *desc = ring_desc(tx_ring_mem);
    struct vring_avail_hdr *avail = ring_avail_hdr(tx_ring_mem, tx_qsz);
    volatile uint16_t *avail_ring = ring_avail_ring(tx_ring_mem, tx_qsz);
    volatile struct vring_used_hdr *used = ring_used_hdr(tx_ring_mem, tx_qsz);

    mem_barrier();
    while (tx_last_used != used->idx) {
        tx_last_used++;
    }

    const uint8_t *src = (const uint8_t *)packet_data;
    for (int i = 0; i < length; i++) {
        tx_buf[i] = src[i];
    }

    uint8_t *h = (uint8_t *)&tx_hdr;
    for (unsigned int i = 0; i < sizeof(struct virtio_net_hdr); i++) h[i] = 0;

    desc[TX_BUF_DESC_IDX].len = (uint32_t)length;
    uint16_t avail_slot = (uint16_t)(avail->idx % tx_qsz);
    avail_ring[avail_slot] = TX_HDR_DESC_IDX;
    mem_barrier();
    avail->idx++;
    mem_barrier();

    outw((uint16_t)(virtio_io_base + VIRTIO_PCI_QUEUE_NOTIFY), TX_QUEUE_IDX);

    for (int spin = 0; spin < TX_SPIN_LIMIT; spin++) {
        mem_barrier();
        if (tx_last_used != used->idx) break;
        __asm__ __volatile__("pause");
    }
    if (tx_last_used != used->idx) {
        tx_last_used = used->idx;
    }
}
