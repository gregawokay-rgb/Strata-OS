#include <stdint.h>
#include <stddef.h>
#include "../include/driver.h"
#include "../include/vfs.h"
#include "../include/terminal.h"

static void compat_demo_print_bytes(const char *buf, size_t len) {
    char tmp[128]; size_t pos = 0;
    while (pos < len) {
        size_t n = len - pos;
        if (n > sizeof(tmp) - 1U) n = sizeof(tmp) - 1U;
        for (size_t i = 0; i < n; i++) tmp[i] = buf[pos + i];
        tmp[n] = '\0';
        terminal_print(tmp);
        pos += n;
    }
}

static ssize_t strata_dev_read(vnode_t *vn, void *buf, size_t len, size_t offset) {
    (void)vn;
    const char *msg = "Strata OS compatibility layer active\n";
    size_t msg_len = 36;
    if (offset >= msg_len) return 0;
    size_t avail = msg_len - offset;
    size_t n = len < avail ? len : avail;
    uint8_t *dst = (uint8_t *)buf;
    for (size_t i = 0; i < n; i++) dst[i] = (uint8_t)msg[offset + i];
    return (ssize_t)n;
}

static ssize_t strata_dev_write(vnode_t *vn, const void *buf, size_t len, size_t offset) {
    (void)vn; (void)offset;
    compat_demo_print_bytes((const char *)buf, len);
    return (ssize_t)len;
}

static const vnode_ops_t strata_dev_ops = {
    .read = strata_dev_read, .write = strata_dev_write, .ioctl = NULL, .close = NULL
};

static int demo_pci_probe(pci_device_t *dev) {
    return (dev && dev->vendor_id != 0xFFFFU) ? 0 : -1;
}

static int demo_pci_init(pci_device_t *dev) { (void)dev; return 0; }

static const driver_t demo_pci_driver = {
    .name = "strata_pci_probe", .probe = demo_pci_probe, .init = demo_pci_init, .irq_handler = NULL
};

void strata_compat_init(void) {
    vfs_register_node("/dev/strata_info", &strata_dev_ops, NULL);
    driver_register(&demo_pci_driver);
    pci_bus_scan(NULL);
}
