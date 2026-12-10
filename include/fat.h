#ifndef FAT_H
#define FAT_H

#include <stdint.h>

typedef int (*fat_sector_read_fn)(uint32_t lba, uint16_t count, uint8_t *buf);
typedef int (*fat_sector_write_fn)(uint32_t lba, uint16_t count, const uint8_t *buf);

void fat_init(void);
int fat_file_exists(const char *filename);
void fat_set_block_io(fat_sector_read_fn reader, fat_sector_write_fn writer);
int fat_mount_usb(void);
int fat_is_mounted(void);
void fat_list_usb(void);
int fat_read_usb_file(const char *name83, uint8_t *buf, uint32_t max_len);
int fat_write_usb_file(const char *name83, const uint8_t *buf, uint32_t len);

/* Strata OS FAT64 (64-bit cluster entries & 64-bit sector counts) */
int fat64_format_usb(uint64_t total_sectors, uint8_t sectors_per_cluster);
int fat64_mount_usb(void);
void fat64_list_usb(void);
int fat64_read_usb_file(const char *name83, uint8_t *buf, uint32_t max_len);
int fat64_write_usb_file(const char *name83, const uint8_t *buf, uint32_t len);

#endif
