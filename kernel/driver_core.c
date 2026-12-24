#include <stdint.h>
#include <stddef.h>
#include "../include/driver.h"

extern phys_addr_t pmm_alloc_contiguous(size_t pages, size_t align_pages);
extern void pmm_free_contiguous(phys_addr_t paddr, size_t pages);

static inline void outl_port(uint16_t port, uint32_t val) {
    __asm__ volatile ("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint32_t inl_port(uint16_t port) {
    uint32_t ret;
    __asm__ volatile ("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static const driver_t *drivers[MAX_REGISTERED_DRIVERS];
static int driver_count = 0;
static pci_device_t pci_devices[MAX_PCI_DEVICES];
static int pci_device_count = 0;

uint32_t pci_cfg_read32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset) {
    uint32_t addr = (1U << 31) | ((uint32_t)bus << 16) |
                    ((uint32_t)(slot & 0x1FU) << 11) |
                    ((uint32_t)(func & 0x07U) << 8) | ((uint32_t)offset & 0xFCU);
    outl_port(0xCF8U, addr);
    return inl_port(0xCFCU);
}

void pci_cfg_write32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset, uint32_t val) {
    uint32_t addr = (1U << 31) | ((uint32_t)bus << 16) |
                    ((uint32_t)(slot & 0x1FU) << 11) |
                    ((uint32_t)(func & 0x07U) << 8) | ((uint32_t)offset & 0xFCU);
    outl_port(0xCF8U, addr);
    outl_port(0xCFCU, val);
}

int pci_enable_bus_master(const pci_device_t *dev) {
    if (!dev) return -1;
    uint32_t cmd_status = pci_cfg_read32(dev->bus, dev->slot, dev->func, 0x04);
    /* Enable I/O space (bit 0), Memory space (bit 1), and Bus Master (bit 2) */
    uint32_t new_cmd = cmd_status | 0x0007U;
    pci_cfg_write32(dev->bus, dev->slot, dev->func, 0x04, new_cmd);
    return 0;
}

int pci_decode_bar(const pci_device_t *dev, int bar_idx,
                   uint64_t *base_out, int *is_io_out) {
    if (!dev || bar_idx < 0 || bar_idx >= 6 || !base_out) return -1;
    uint32_t raw = dev->bar[bar_idx];
    if (raw == 0 || raw == 0xFFFFFFFFU) return -1;

    if (raw & 0x1U) {
        if (is_io_out) *is_io_out = 1;
        *base_out = (uint64_t)(raw & ~0x3U);
        return 0;
    }

    if (is_io_out) *is_io_out = 0;
    uint32_t mem_type = (raw >> 1) & 0x3U;
    uint64_t base = (uint64_t)(raw & ~0xFU);
    if (mem_type == 0x2U && bar_idx + 1 < 6) {
        uint64_t hi = (uint64_t)dev->bar[bar_idx + 1];
        base |= (hi << 32);
    }
    *base_out = base;
    return 0;
}

static void bind_drivers(pci_device_t *dev) {
    for (int i = 0; i < driver_count; i++) {
        if (drivers[i]->probe && drivers[i]->probe(dev) == 0 && drivers[i]->init) {
            drivers[i]->init(dev);
        }
    }
}

int pci_bus_scan(void (*on_device)(pci_device_t *dev)) {
    pci_device_count = 0;
    for (uint16_t b = 0; b < 256; b++) {
        for (uint8_t s = 0; s < 32; s++) {
            for (uint8_t f = 0; f < 8; f++) {
                uint32_t id = pci_cfg_read32((uint8_t)b, s, f, 0x00);
                uint16_t vendor = (uint16_t)(id & 0xFFFFU);
                if (vendor == 0xFFFFU) {
                    if (f == 0) break;
                    continue;
                }
                if (pci_device_count >= MAX_PCI_DEVICES) return pci_device_count;

                uint32_t cls = pci_cfg_read32((uint8_t)b, s, f, 0x08);
                uint32_t intr = pci_cfg_read32((uint8_t)b, s, f, 0x3C);

                pci_device_t dev = {0};
                dev.bus = (uint8_t)b;
                dev.slot = s;
                dev.func = f;
                dev.vendor_id = vendor;
                dev.device_id = (uint16_t)((id >> 16) & 0xFFFFU);
                dev.prog_if = (uint8_t)((cls >> 8) & 0xFFU);
                dev.subclass = (uint8_t)((cls >> 16) & 0xFFU);
                dev.class_code = (uint8_t)((cls >> 24) & 0xFFU);
                dev.irq_line = (uint8_t)(intr & 0xFFU);
                for (int bar_i = 0; bar_i < 6; bar_i++) {
                    dev.bar[bar_i] = pci_cfg_read32((uint8_t)b, s, f, (uint8_t)(0x10 + bar_i * 4));
                }

                pci_devices[pci_device_count] = dev;
                pci_device_t *stored = &pci_devices[pci_device_count++];
                bind_drivers(stored);
                if (on_device) on_device(stored);

                if (f == 0 && (((pci_cfg_read32((uint8_t)b, s, f, 0x0C) >> 16) & 0x80U) == 0)) {
                    break;
                }
            }
        }
    }
    return pci_device_count;
}

int driver_register(const driver_t *drv) {
    if (!drv || driver_count >= MAX_REGISTERED_DRIVERS) return -1;
    drivers[driver_count++] = drv;
    return 0;
}

void driver_dispatch_irq(uint8_t irq) {
    for (int i = 0; i < pci_device_count; i++) {
        if (pci_devices[i].irq_line == irq) {
            for (int d = 0; d < driver_count; d++) {
                if (drivers[d]->irq_handler) drivers[d]->irq_handler(&pci_devices[i]);
            }
        }
    }
}

int dma_alloc(size_t size, size_t align, dma_buffer_t *out) {
    if (!out || size == 0) return -1;
    size_t pages = (size + PAGE_SIZE - 1U) / PAGE_SIZE;
    size_t align_pages = (align > PAGE_SIZE) ? ((align + PAGE_SIZE - 1U) / PAGE_SIZE) : 1U;
    phys_addr_t p = pmm_alloc_contiguous(pages, align_pages);
    if (!p) return -1;
    out->phys = p;
    out->virt = (void *)(uintptr_t)p;
    out->size = pages * PAGE_SIZE;
    return 0;
}

void dma_free(dma_buffer_t *buf) {
    if (!buf || !buf->phys) return;
    size_t pages = (buf->size + PAGE_SIZE - 1U) / PAGE_SIZE;
    if (pages == 0) pages = 1;
    pmm_free_contiguous(buf->phys, pages);
    buf->phys = 0;
    buf->virt = NULL;
    buf->size = 0;
}
