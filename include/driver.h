#ifndef STRATA_DRIVER_H
#define STRATA_DRIVER_H

#include <stdint.h>
#include <stddef.h>
#include "mm.h"

#define MAX_REGISTERED_DRIVERS 32
#define MAX_PCI_DEVICES        64

typedef struct pci_device {
    uint8_t  bus;
    uint8_t  slot;
    uint8_t  func;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t  class_code;
    uint8_t  subclass;
    uint8_t  prog_if;
    uint8_t  irq_line;
    uint32_t bar[6];
} pci_device_t;

typedef struct dma_buffer {
    void        *virt;
    phys_addr_t  phys;
    size_t       size;
} dma_buffer_t;

typedef struct driver {
    const char *name;
    int  (*probe)(pci_device_t *dev);
    int  (*init)(pci_device_t *dev);
    void (*irq_handler)(pci_device_t *dev);
} driver_t;

uint32_t pci_cfg_read32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset);
int      pci_bus_scan(void (*on_device)(pci_device_t *dev));
int      driver_register(const driver_t *drv);
void     driver_dispatch_irq(uint8_t irq);
int      dma_alloc(size_t size, size_t align, dma_buffer_t *out);
void     dma_free(dma_buffer_t *buf);

#endif
