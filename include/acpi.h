#ifndef ACPI_H
#define ACPI_H

#include <stdint.h>

struct rsdp_descriptor {
    char signature[8];
    uint8_t checksum;
    char oem_id[6];
    uint8_t revision;
    uint32_t rsdt_address;
} __attribute__((packed));

struct rsdt_descriptor {
    struct rsdp_descriptor rsdp;
    char signature[4];
    uint32_t length;
    uint8_t revision;
    uint8_t checksum;
    char oem_id[6];
    char oem_table_id[8];
    uint32_t oem_revision;
    uint32_t creator_id;
    uint32_t creator_revision;
} __attribute__((packed));

struct fadt_descriptor {
    char signature[4];
    uint32_t length;
    uint8_t fields[40];
    uint32_t pm1a_cnt_blk;
    uint32_t pm1b_cnt_blk;
} __attribute__((packed));

void acpi_init(void);
void acpi_poweroff(void);

#endif
