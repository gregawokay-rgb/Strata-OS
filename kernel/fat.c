#include <stdint.h>
#include "../include/fat.h"
#include "../include/usb.h"
#include "../include/terminal.h"

#define FAT_TYPE_NONE  0
#define FAT_TYPE_FAT16 16
#define FAT_TYPE_FAT32 32
#define FAT_TYPE_FAT64 64

#define FAT64_MAGIC_0 'S'
#define FAT64_MAGIC_1 'F'
#define FAT64_MAGIC_2 '6'
#define FAT64_MAGIC_3 '4'
#define FAT64_EOC     0x0FFFFFFFFFFFFFFFULL

#define FAT_ATTR_READ_ONLY 0x01U
#define FAT_ATTR_HIDDEN    0x02U
#define FAT_ATTR_SYSTEM    0x04U
#define FAT_ATTR_VOLUME_ID 0x08U
#define FAT_ATTR_DIRECTORY 0x10U
#define FAT_ATTR_ARCHIVE   0x20U
#define FAT_ATTR_LFN       0x0FU

typedef struct __attribute__((packed)) {
    uint8_t  jmp_boot[3];
    uint8_t  oem_name[8];
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  num_fats;
    uint16_t root_entry_count;
    uint16_t total_sectors_16;
    uint8_t  media_type;
    uint16_t fat_size_16;
    uint16_t sectors_per_track;
    uint16_t num_heads;
    uint32_t hidden_sectors;
    uint32_t total_sectors_32;
    union {
        struct __attribute__((packed)) {
            uint8_t  drv_num;
            uint8_t  reserved1;
            uint8_t  boot_sig;
            uint32_t vol_id;
            uint8_t  vol_label[11];
            uint8_t  fs_type[8];
        } fat16;
        struct __attribute__((packed)) {
            uint32_t fat_size_32;
            uint16_t ext_flags;
            uint16_t fs_ver;
            uint32_t root_cluster;
            uint16_t fs_info;
            uint16_t bk_boot_sec;
            uint8_t  reserved[12];
            uint8_t  drv_num;
            uint8_t  reserved1;
            uint8_t  boot_sig;
            uint32_t vol_id;
            uint8_t  vol_label[11];
            uint8_t  fs_type[8];
        } fat32;
    } ext;
} fat_bpb_t;

typedef struct __attribute__((packed)) {
    uint8_t  magic[4];          /* "SF64" */
    uint16_t version;           /* 1 */
    uint16_t bytes_per_sector;  /* 512 */
    uint32_t sectors_per_cluster;
    uint32_t reserved_sectors;
    uint32_t num_fats;
    uint64_t fat_sectors;
    uint64_t total_sectors;
    uint64_t root_cluster;      /* starts at 2 */
    uint64_t first_data_lba;
    uint64_t total_clusters;
} fat64_super_t;

typedef struct __attribute__((packed)) {
    uint8_t  name[11];
    uint8_t  attr;
    uint8_t  nt_res;
    uint8_t  crt_time_tenth;
    uint16_t crt_time;
    uint16_t crt_date;
    uint16_t lst_acc_date;
    uint16_t fst_clus_hi;
    uint16_t wrt_time;
    uint16_t wrt_date;
    uint16_t fst_clus_lo;
    uint32_t file_size;
} fat_dirent_t;

typedef struct __attribute__((packed)) {
    uint8_t  name[11];
    uint8_t  attr;
    uint8_t  reserved[3];
    uint64_t first_cluster;
    uint64_t file_size;
} fat64_dirent_t;

static fat_sector_read_fn  sec_read_fn  = 0;
static fat_sector_write_fn sec_write_fn = 0;

static int      fat_mounted = 0;
static int      fat_type = FAT_TYPE_NONE;
static uint32_t part_start_lba = 0U;
static uint32_t bytes_per_sec = 512U;
static uint32_t secs_per_clus = 1U;
static uint32_t reserved_secs = 1U;
static uint32_t num_fats = 2U;
static uint32_t fat_secs = 0U;
static uint32_t root_ent_cnt = 0U;
static uint32_t root_dir_secs = 0U;
static uint32_t first_data_lba = 0U;
static uint32_t root_cluster = 2U;
static uint32_t total_clusters = 0U;

/* FAT64 active volume state */
static int      f64_mounted = 0;
static uint64_t f64_part_lba = 0ULL;
static uint32_t f64_bytes_per_sec = 512U;
static uint32_t f64_secs_per_clus = 1U;
static uint32_t f64_reserved_secs = 1U;
static uint32_t f64_num_fats = 2U;
static uint64_t f64_fat_secs = 0ULL;
static uint64_t f64_root_clus = 2ULL;
static uint64_t f64_first_data_lba = 0ULL;
static uint64_t f64_total_clusters = 0ULL;

static uint8_t sec_buf[512];

static int read_dev_sector(uint32_t lba, uint8_t *buf) {
    if (sec_read_fn) return sec_read_fn(lba, 1U, buf);
    if (usb_msc_is_ready()) return usb_msc_read_sectors(lba, 1U, buf);
    return -1;
}

static int write_dev_sector(uint32_t lba, const uint8_t *buf) {
    if (sec_write_fn) return sec_write_fn(lba, 1U, buf);
    if (usb_msc_is_ready()) return usb_msc_write_sectors(lba, 1U, buf);
    return -1;
}

static uint32_t cluster_to_lba(uint32_t cluster) {
    if (cluster < 2U) return first_data_lba;
    return first_data_lba + ((cluster - 2U) * secs_per_clus);
}

static uint32_t fat_get_next_cluster(uint32_t cluster) {
    if (fat_type == FAT_TYPE_FAT32) {
        uint32_t fat_offset = cluster * 4U;
        uint32_t fat_lba = part_start_lba + reserved_secs + (fat_offset / bytes_per_sec);
        uint32_t ent_off = fat_offset % bytes_per_sec;
        if (read_dev_sector(fat_lba, sec_buf) != 0) return 0x0FFFFFFFU;
        uint32_t val = ((uint32_t)sec_buf[ent_off]) |
                       ((uint32_t)sec_buf[ent_off + 1U] << 8) |
                       ((uint32_t)sec_buf[ent_off + 2U] << 16) |
                       ((uint32_t)sec_buf[ent_off + 3U] << 24);
        return val & 0x0FFFFFFFU;
    } else if (fat_type == FAT_TYPE_FAT16) {
        uint32_t fat_offset = cluster * 2U;
        uint32_t fat_lba = part_start_lba + reserved_secs + (fat_offset / bytes_per_sec);
        uint32_t ent_off = fat_offset % bytes_per_sec;
        if (read_dev_sector(fat_lba, sec_buf) != 0) return 0xFFFFU;
        return (uint32_t)sec_buf[ent_off] | ((uint32_t)sec_buf[ent_off + 1U] << 8);
    }
    return 0xFFFFFFFFU;
}

static int fat_set_cluster_entry(uint32_t cluster, uint32_t value) {
    if (fat_type == FAT_TYPE_FAT32) {
        uint32_t fat_offset = cluster * 4U;
        uint32_t ent_off = fat_offset % bytes_per_sec;
        uint32_t rel_sec = fat_offset / bytes_per_sec;
        for (uint32_t f = 0U; f < num_fats; f++) {
            uint32_t fat_lba = part_start_lba + reserved_secs + (f * fat_secs) + rel_sec;
            if (read_dev_sector(fat_lba, sec_buf) != 0) return -1;
            uint32_t orig = ((uint32_t)sec_buf[ent_off + 3U] << 24) & 0xF0000000U;
            uint32_t nv = orig | (value & 0x0FFFFFFFU);
            sec_buf[ent_off]      = (uint8_t)(nv & 0xFFU);
            sec_buf[ent_off + 1U] = (uint8_t)((nv >> 8) & 0xFFU);
            sec_buf[ent_off + 2U] = (uint8_t)((nv >> 16) & 0xFFU);
            sec_buf[ent_off + 3U] = (uint8_t)((nv >> 24) & 0xFFU);
            if (write_dev_sector(fat_lba, sec_buf) != 0) return -1;
        }
        return 0;
    } else if (fat_type == FAT_TYPE_FAT16) {
        uint32_t fat_offset = cluster * 2U;
        uint32_t ent_off = fat_offset % bytes_per_sec;
        uint32_t rel_sec = fat_offset / bytes_per_sec;
        uint16_t nv = (uint16_t)(value & 0xFFFFU);
        for (uint32_t f = 0U; f < num_fats; f++) {
            uint32_t fat_lba = part_start_lba + reserved_secs + (f * fat_secs) + rel_sec;
            if (read_dev_sector(fat_lba, sec_buf) != 0) return -1;
            sec_buf[ent_off]      = (uint8_t)(nv & 0xFFU);
            sec_buf[ent_off + 1U] = (uint8_t)((nv >> 8) & 0xFFU);
            if (write_dev_sector(fat_lba, sec_buf) != 0) return -1;
        }
        return 0;
    }
    return -1;
}

static uint32_t fat_alloc_cluster(void) {
    uint32_t eoc = (fat_type == FAT_TYPE_FAT32) ? 0x0FFFFFFFU : 0xFFFFU;
    for (uint32_t c = 2U; c < total_clusters + 2U; c++) {
        uint32_t nxt = fat_get_next_cluster(c);
        if (nxt == 0U) {
            if (fat_set_cluster_entry(c, eoc) == 0) return c;
            return 0U;
        }
    }
    return 0U;
}

static int fat_is_eoc(uint32_t cluster) {
    if (fat_type == FAT_TYPE_FAT32) return cluster >= 0x0FFFFFF8U;
    return cluster >= 0xFFF8U;
}

static char up_char(char c) {
    if (c >= 'a' && c <= 'z') return (char)(c - 32);
    return c;
}

static void format_name_83(const char *input, uint8_t out11[11]) {
    for (int i = 0; i < 11; i++) out11[i] = ' ';
    if (!input) return;

    int i = 0;
    int pos = 0;
    while (input[i] != '\0' && input[i] != '.' && pos < 8) {
        char c = up_char(input[i]);
        if (c != ' ') out11[pos++] = (uint8_t)c;
        i++;
    }
    while (input[i] != '\0' && input[i] != '.') i++;
    if (input[i] == '.') {
        i++;
        int ext_pos = 8;
        while (input[i] != '\0' && ext_pos < 11) {
            char c = up_char(input[i]);
            if (c != ' ') out11[ext_pos++] = (uint8_t)c;
            i++;
        }
    }
}

static int name11_eq(const uint8_t a[11], const uint8_t b[11]) {
    for (int i = 0; i < 11; i++) {
        if (a[i] != b[i]) return 0;
    }
    return 1;
}

static int parse_bpb_at_lba(uint32_t lba) {
    if (read_dev_sector(lba, sec_buf) != 0) return -1;
    if (sec_buf[510] != 0x55U || sec_buf[511] != 0xAAU) return -1;

    const fat_bpb_t *bpb = (const fat_bpb_t *)sec_buf;
    if (bpb->bytes_per_sector != 512U || bpb->sectors_per_cluster == 0U || bpb->num_fats == 0U) {
        return -1;
    }

    uint32_t fsz = bpb->fat_size_16 ? (uint32_t)bpb->fat_size_16 : bpb->ext.fat32.fat_size_32;
    uint32_t tot_sec = bpb->total_sectors_16 ? (uint32_t)bpb->total_sectors_16 : bpb->total_sectors_32;
    if (fsz == 0U || tot_sec == 0U) return -1;

    uint32_t r_secs = ((uint32_t)bpb->root_entry_count * 32U + bpb->bytes_per_sector - 1U) / bpb->bytes_per_sector;
    uint32_t data_sec = tot_sec - (bpb->reserved_sectors + (bpb->num_fats * fsz) + r_secs);
    uint32_t clus_cnt = data_sec / bpb->sectors_per_cluster;

    part_start_lba = lba;
    bytes_per_sec = bpb->bytes_per_sector;
    secs_per_clus = bpb->sectors_per_cluster;
    reserved_secs = bpb->reserved_sectors;
    num_fats = bpb->num_fats;
    fat_secs = fsz;
    root_ent_cnt = bpb->root_entry_count;
    root_dir_secs = r_secs;
    first_data_lba = lba + reserved_secs + (num_fats * fat_secs) + root_dir_secs;
    total_clusters = clus_cnt;

    if (clus_cnt >= 65525U) {
        fat_type = FAT_TYPE_FAT32;
        root_cluster = bpb->ext.fat32.root_cluster ? bpb->ext.fat32.root_cluster : 2U;
    } else {
        fat_type = FAT_TYPE_FAT16;
        root_cluster = 0U;
    }
    return 0;
}

void fat_set_block_io(fat_sector_read_fn reader, fat_sector_write_fn writer) {
    sec_read_fn = reader;
    sec_write_fn = writer;
    fat_mounted = 0;
    fat_type = FAT_TYPE_NONE;
    f64_mounted = 0;
}

int fat_mount_usb(void) {
    fat_mounted = 0;
    fat_type = FAT_TYPE_NONE;

    if (parse_bpb_at_lba(0U) == 0) {
        fat_mounted = 1;
        return 0;
    }

    if (read_dev_sector(0U, sec_buf) != 0) return -1;
    for (int p = 0; p < 4; p++) {
        int off = 446 + (p * 16);
        uint8_t ptype = sec_buf[off + 4];
        uint32_t plba = ((uint32_t)sec_buf[off + 8]) |
                        ((uint32_t)sec_buf[off + 9] << 8) |
                        ((uint32_t)sec_buf[off + 10] << 16) |
                        ((uint32_t)sec_buf[off + 11] << 24);
        if (ptype != 0U && plba > 0U && parse_bpb_at_lba(plba) == 0) {
            fat_mounted = 1;
            return 0;
        }
    }
    return -1;
}

int fat_is_mounted(void) {
    return (fat_mounted || f64_mounted) ? 1 : 0;
}

static void print_dirent_name(const fat_dirent_t *de) {
    char out[14];
    int pos = 0;
    for (int i = 0; i < 8 && de->name[i] != ' '; i++) {
        out[pos++] = (char)de->name[i];
    }
    int has_ext = 0;
    for (int i = 8; i < 11; i++) {
        if (de->name[i] != ' ') {
            has_ext = 1;
            break;
        }
    }
    if (has_ext) {
        out[pos++] = '.';
        for (int i = 8; i < 11 && de->name[i] != ' '; i++) {
            out[pos++] = (char)de->name[i];
        }
    }
    out[pos] = '\0';
    terminal_print("  ");
    terminal_print(out);
    terminal_print("\n");
}

void fat_list_usb(void) {
    if (f64_mounted) {
        fat64_list_usb();
        return;
    }
    if (!fat_mounted && fat_mount_usb() != 0) {
        if (fat64_mount_usb() == 0) {
            fat64_list_usb();
            return;
        }
        terminal_print("[FAT] No FAT16/FAT32/FAT64 volume found on USB storage.\n");
        return;
    }

    if (fat_type == FAT_TYPE_FAT16) {
        uint32_t root_lba = part_start_lba + reserved_secs + (num_fats * fat_secs);
        for (uint32_t s = 0U; s < root_dir_secs; s++) {
            if (read_dev_sector(root_lba + s, sec_buf) != 0) return;
            const fat_dirent_t *ents = (const fat_dirent_t *)sec_buf;
            for (unsigned int i = 0U; i < (bytes_per_sec / sizeof(fat_dirent_t)); i++) {
                if (ents[i].name[0] == 0x00U) return;
                if (ents[i].name[0] == 0xE5U || ents[i].attr == FAT_ATTR_LFN) continue;
                if ((ents[i].attr & FAT_ATTR_VOLUME_ID) != 0U) continue;
                print_dirent_name(&ents[i]);
            }
        }
    } else {
        uint32_t clus = root_cluster;
        while (clus >= 2U && !fat_is_eoc(clus)) {
            uint32_t base = cluster_to_lba(clus);
            for (uint32_t s = 0U; s < secs_per_clus; s++) {
                if (read_dev_sector(base + s, sec_buf) != 0) return;
                const fat_dirent_t *ents = (const fat_dirent_t *)sec_buf;
                for (unsigned int i = 0U; i < (bytes_per_sec / sizeof(fat_dirent_t)); i++) {
                    if (ents[i].name[0] == 0x00U) return;
                    if (ents[i].name[0] == 0xE5U || ents[i].attr == FAT_ATTR_LFN) continue;
                    if ((ents[i].attr & FAT_ATTR_VOLUME_ID) != 0U) continue;
                    print_dirent_name(&ents[i]);
                }
            }
            clus = fat_get_next_cluster(clus);
        }
    }
}

int fat_read_usb_file(const char *name83, uint8_t *buf, uint32_t max_len) {
    if (!name83 || !buf || max_len == 0U) return -1;
    if (f64_mounted) {
        return fat64_read_usb_file(name83, buf, max_len);
    }
    if (!fat_mounted && fat_mount_usb() != 0) {
        if (fat64_mount_usb() == 0) {
            return fat64_read_usb_file(name83, buf, max_len);
        }
        return -1;
    }

    uint8_t target[11];
    format_name_83(name83, target);

    int found = 0;
    uint32_t start_clus = 0U;
    uint32_t file_size = 0U;

    if (fat_type == FAT_TYPE_FAT16) {
        uint32_t root_lba = part_start_lba + reserved_secs + (num_fats * fat_secs);
        for (uint32_t s = 0U; s < root_dir_secs && !found; s++) {
            if (read_dev_sector(root_lba + s, sec_buf) != 0) return -1;
            const fat_dirent_t *ents = (const fat_dirent_t *)sec_buf;
            for (unsigned int i = 0U; i < (bytes_per_sec / sizeof(fat_dirent_t)); i++) {
                if (ents[i].name[0] == 0x00U) break;
                if (ents[i].name[0] == 0xE5U || ents[i].attr == FAT_ATTR_LFN) continue;
                if ((ents[i].attr & (FAT_ATTR_VOLUME_ID | FAT_ATTR_DIRECTORY)) != 0U) continue;
                if (name11_eq(ents[i].name, target)) {
                    start_clus = ents[i].fst_clus_lo;
                    file_size = ents[i].file_size;
                    found = 1;
                    break;
                }
            }
        }
    } else {
        uint32_t clus = root_cluster;
        while (clus >= 2U && !fat_is_eoc(clus) && !found) {
            uint32_t base = cluster_to_lba(clus);
            for (uint32_t s = 0U; s < secs_per_clus && !found; s++) {
                if (read_dev_sector(base + s, sec_buf) != 0) return -1;
                const fat_dirent_t *ents = (const fat_dirent_t *)sec_buf;
                for (unsigned int i = 0U; i < (bytes_per_sec / sizeof(fat_dirent_t)); i++) {
                    if (ents[i].name[0] == 0x00U) break;
                    if (ents[i].name[0] == 0xE5U || ents[i].attr == FAT_ATTR_LFN) continue;
                    if ((ents[i].attr & (FAT_ATTR_VOLUME_ID | FAT_ATTR_DIRECTORY)) != 0U) continue;
                    if (name11_eq(ents[i].name, target)) {
                        start_clus = ((uint32_t)ents[i].fst_clus_hi << 16) | ents[i].fst_clus_lo;
                        file_size = ents[i].file_size;
                        found = 1;
                        break;
                    }
                }
            }
            clus = fat_get_next_cluster(clus);
        }
    }

    if (!found) return -1;
    uint32_t to_read = (file_size < max_len) ? file_size : max_len;
    uint32_t copied = 0U;
    uint32_t cur = start_clus;

    while (copied < to_read && cur >= 2U && !fat_is_eoc(cur)) {
        uint32_t base = cluster_to_lba(cur);
        for (uint32_t s = 0U; s < secs_per_clus && copied < to_read; s++) {
            if (read_dev_sector(base + s, sec_buf) != 0) return -1;
            for (uint32_t b = 0U; b < bytes_per_sec && copied < to_read; b++) {
                buf[copied++] = sec_buf[b];
            }
        }
        cur = fat_get_next_cluster(cur);
    }
    return (int)copied;
}

int fat_write_usb_file(const char *name83, const uint8_t *buf, uint32_t len) {
    if (!name83 || (!buf && len > 0U)) return -1;
    if (f64_mounted) {
        return fat64_write_usb_file(name83, buf, len);
    }
    if (!fat_mounted && fat_mount_usb() != 0) {
        if (fat64_mount_usb() == 0) {
            return fat64_write_usb_file(name83, buf, len);
        }
        return -1;
    }

    uint8_t target[11];
    format_name_83(name83, target);

    uint32_t clus_bytes = bytes_per_sec * secs_per_clus;
    uint32_t needed_clusters = (len == 0U) ? 1U : ((len + clus_bytes - 1U) / clus_bytes);
    uint32_t first_clus = fat_alloc_cluster();
    if (first_clus == 0U) return -1;

    uint32_t prev_clus = first_clus;
    uint32_t eoc = (fat_type == FAT_TYPE_FAT32) ? 0x0FFFFFFFU : 0xFFFFU;
    for (uint32_t c = 1U; c < needed_clusters; c++) {
        uint32_t nxt = fat_alloc_cluster();
        if (nxt == 0U) return -1;
        if (fat_set_cluster_entry(prev_clus, nxt) != 0) return -1;
        prev_clus = nxt;
    }
    if (fat_set_cluster_entry(prev_clus, eoc) != 0) return -1;

    uint32_t written = 0U;
    uint32_t cur = first_clus;
    for (uint32_t c = 0U; c < needed_clusters; c++) {
        uint32_t base = cluster_to_lba(cur);
        for (uint32_t s = 0U; s < secs_per_clus; s++) {
            for (uint32_t b = 0U; b < bytes_per_sec; b++) {
                sec_buf[b] = (written < len) ? buf[written++] : 0U;
            }
            if (write_dev_sector(base + s, sec_buf) != 0) return -1;
        }
        cur = fat_get_next_cluster(cur);
    }

    if (fat_type == FAT_TYPE_FAT16) {
        uint32_t root_lba = part_start_lba + reserved_secs + (num_fats * fat_secs);
        for (uint32_t s = 0U; s < root_dir_secs; s++) {
            if (read_dev_sector(root_lba + s, sec_buf) != 0) return -1;
            fat_dirent_t *ents = (fat_dirent_t *)sec_buf;
            for (unsigned int i = 0U; i < (bytes_per_sec / sizeof(fat_dirent_t)); i++) {
                if (ents[i].name[0] == 0x00U || ents[i].name[0] == 0xE5U || name11_eq(ents[i].name, target)) {
                    for (int k = 0; k < 11; k++) ents[i].name[k] = target[k];
                    ents[i].attr = FAT_ATTR_ARCHIVE;
                    ents[i].fst_clus_hi = 0U;
                    ents[i].fst_clus_lo = (uint16_t)(first_clus & 0xFFFFU);
                    ents[i].file_size = len;
                    return write_dev_sector(root_lba + s, sec_buf);
                }
            }
        }
    } else {
        uint32_t clus = root_cluster;
        while (clus >= 2U && !fat_is_eoc(clus)) {
            uint32_t base = cluster_to_lba(clus);
            for (uint32_t s = 0U; s < secs_per_clus; s++) {
                if (read_dev_sector(base + s, sec_buf) != 0) return -1;
                fat_dirent_t *ents = (fat_dirent_t *)sec_buf;
                for (unsigned int i = 0U; i < (bytes_per_sec / sizeof(fat_dirent_t)); i++) {
                    if (ents[i].name[0] == 0x00U || ents[i].name[0] == 0xE5U || name11_eq(ents[i].name, target)) {
                        for (int k = 0; k < 11; k++) ents[i].name[k] = target[k];
                        ents[i].attr = FAT_ATTR_ARCHIVE;
                        ents[i].fst_clus_hi = (uint16_t)((first_clus >> 16) & 0xFFFFU);
                        ents[i].fst_clus_lo = (uint16_t)(first_clus & 0xFFFFU);
                        ents[i].file_size = len;
                        return write_dev_sector(base + s, sec_buf);
                    }
                }
            }
            clus = fat_get_next_cluster(clus);
        }
    }
    return -1;
}

/* --- FAT64 Implementation --- */

static uint64_t f64_cluster_to_lba(uint64_t cluster) {
    if (cluster < 2ULL) return f64_first_data_lba;
    return f64_first_data_lba + ((cluster - 2ULL) * (uint64_t)f64_secs_per_clus);
}

static uint64_t f64_get_next_cluster(uint64_t cluster) {
    uint64_t fat_offset = cluster * 8ULL;
    uint64_t rel_sec = fat_offset / (uint64_t)f64_bytes_per_sec;
    uint32_t ent_off = (uint32_t)(fat_offset % (uint64_t)f64_bytes_per_sec);
    uint64_t fat_lba = f64_part_lba + (uint64_t)f64_reserved_secs + rel_sec;
    if (fat_lba > 0xFFFFFFFFULL) return FAT64_EOC;
    if (read_dev_sector((uint32_t)fat_lba, sec_buf) != 0) return FAT64_EOC;

    uint64_t val = 0ULL;
    for (int b = 0; b < 8; b++) {
        val |= ((uint64_t)sec_buf[ent_off + (uint32_t)b]) << (b * 8);
    }
    return val;
}

static int f64_set_cluster_entry(uint64_t cluster, uint64_t value) {
    uint64_t fat_offset = cluster * 8ULL;
    uint64_t rel_sec = fat_offset / (uint64_t)f64_bytes_per_sec;
    uint32_t ent_off = (uint32_t)(fat_offset % (uint64_t)f64_bytes_per_sec);

    for (uint32_t f = 0U; f < f64_num_fats; f++) {
        uint64_t fat_lba = f64_part_lba + (uint64_t)f64_reserved_secs +
                           ((uint64_t)f * f64_fat_secs) + rel_sec;
        if (fat_lba > 0xFFFFFFFFULL) return -1;
        if (read_dev_sector((uint32_t)fat_lba, sec_buf) != 0) return -1;
        for (int b = 0; b < 8; b++) {
            sec_buf[ent_off + (uint32_t)b] = (uint8_t)((value >> (b * 8)) & 0xFFULL);
        }
        if (write_dev_sector((uint32_t)fat_lba, sec_buf) != 0) return -1;
    }
    return 0;
}

static uint64_t f64_alloc_cluster(void) {
    for (uint64_t c = 2ULL; c < f64_total_clusters + 2ULL; c++) {
        if (f64_get_next_cluster(c) == 0ULL) {
            if (f64_set_cluster_entry(c, FAT64_EOC) == 0) return c;
            return 0ULL;
        }
    }
    return 0ULL;
}

int fat64_format_usb(uint64_t total_sectors, uint8_t sectors_per_cluster) {
    if (total_sectors < 64ULL) return -1;
    uint32_t spc = sectors_per_cluster ? (uint32_t)sectors_per_cluster : 8U;
    uint32_t res = 2U;
    uint32_t fats = 2U;

    /* Each cluster entry is 8 bytes (uint64_t) */
    uint64_t est_clusters = (total_sectors - res) / spc;
    if (est_clusters < 1ULL) est_clusters = 1ULL;
    uint64_t fat_bytes = est_clusters * 8ULL;
    uint64_t fsz = (fat_bytes + 511ULL) / 512ULL;
    if (fsz < 1ULL) fsz = 1ULL;

    uint64_t first_data = (uint64_t)res + ((uint64_t)fats * fsz);
    uint64_t data_secs = (total_sectors > first_data) ? (total_sectors - first_data) : 0ULL;
    uint64_t clus_cnt = data_secs / spc;

    for (int i = 0; i < 512; i++) sec_buf[i] = 0U;
    fat64_super_t *sb = (fat64_super_t *)sec_buf;
    sb->magic[0] = FAT64_MAGIC_0;
    sb->magic[1] = FAT64_MAGIC_1;
    sb->magic[2] = FAT64_MAGIC_2;
    sb->magic[3] = FAT64_MAGIC_3;
    sb->version = 1U;
    sb->bytes_per_sector = 512U;
    sb->sectors_per_cluster = spc;
    sb->reserved_sectors = res;
    sb->num_fats = fats;
    sb->fat_sectors = fsz;
    sb->total_sectors = total_sectors;
    sb->root_cluster = 2ULL;
    sb->first_data_lba = first_data;
    sb->total_clusters = clus_cnt;
    sec_buf[510] = 0x55U;
    sec_buf[511] = 0xAAU;

    if (write_dev_sector(0U, sec_buf) != 0) return -1;

    f64_part_lba = 0ULL;
    f64_bytes_per_sec = 512U;
    f64_secs_per_clus = spc;
    f64_reserved_secs = res;
    f64_num_fats = fats;
    f64_fat_secs = fsz;
    f64_root_clus = 2ULL;
    f64_first_data_lba = first_data;
    f64_total_clusters = clus_cnt;
    f64_mounted = 1;
    fat_type = FAT_TYPE_FAT64;

    /* Zero first FAT sector and mark cluster 2 (root) as EOC */
    for (int i = 0; i < 512; i++) sec_buf[i] = 0U;
    for (uint32_t f = 0U; f < fats; f++) {
        uint64_t flba = (uint64_t)res + ((uint64_t)f * fsz);
        if (flba <= 0xFFFFFFFFULL) {
            (void)write_dev_sector((uint32_t)flba, sec_buf);
        }
    }
    (void)f64_set_cluster_entry(2ULL, FAT64_EOC);

    /* Zero root directory cluster (cluster 2) */
    uint64_t rlba = f64_cluster_to_lba(2ULL);
    for (uint32_t s = 0U; s < spc && (rlba + s) <= 0xFFFFFFFFULL; s++) {
        (void)write_dev_sector((uint32_t)(rlba + s), sec_buf);
    }

    return 0;
}

int fat64_mount_usb(void) {
    f64_mounted = 0;
    if (read_dev_sector(0U, sec_buf) != 0) return -1;
    const fat64_super_t *sb = (const fat64_super_t *)sec_buf;
    if (sb->magic[0] != FAT64_MAGIC_0 || sb->magic[1] != FAT64_MAGIC_1 ||
        sb->magic[2] != FAT64_MAGIC_2 || sb->magic[3] != FAT64_MAGIC_3 ||
        sb->bytes_per_sector != 512U || sb->sectors_per_cluster == 0U ||
        sb->first_data_lba == 0ULL) {
        return -1;
    }

    f64_part_lba = 0ULL;
    f64_bytes_per_sec = sb->bytes_per_sector;
    f64_secs_per_clus = sb->sectors_per_cluster;
    f64_reserved_secs = sb->reserved_sectors;
    f64_num_fats = sb->num_fats ? sb->num_fats : 1U;
    f64_fat_secs = sb->fat_sectors;
    f64_root_clus = sb->root_cluster ? sb->root_cluster : 2ULL;
    f64_first_data_lba = sb->first_data_lba;
    f64_total_clusters = sb->total_clusters;
    f64_mounted = 1;
    fat_type = FAT_TYPE_FAT64;
    return 0;
}

static void print_f64_dirent_name(const fat64_dirent_t *de) {
    char out[14];
    int pos = 0;
    for (int i = 0; i < 8 && de->name[i] != ' '; i++) {
        out[pos++] = (char)de->name[i];
    }
    int has_ext = 0;
    for (int i = 8; i < 11; i++) {
        if (de->name[i] != ' ') {
            has_ext = 1;
            break;
        }
    }
    if (has_ext) {
        out[pos++] = '.';
        for (int i = 8; i < 11 && de->name[i] != ' '; i++) {
            out[pos++] = (char)de->name[i];
        }
    }
    out[pos] = '\0';
    terminal_print("  ");
    terminal_print(out);
    terminal_print("\n");
}

void fat64_list_usb(void) {
    if (!f64_mounted && fat64_mount_usb() != 0) {
        terminal_print("[FAT64] No FAT64 volume mounted.\n");
        return;
    }

    uint64_t clus = f64_root_clus;
    while (clus >= 2ULL && clus < FAT64_EOC) {
        uint64_t base = f64_cluster_to_lba(clus);
        for (uint32_t s = 0U; s < f64_secs_per_clus; s++) {
            uint64_t lba = base + s;
            if (lba > 0xFFFFFFFFULL) return;
            if (read_dev_sector((uint32_t)lba, sec_buf) != 0) return;
            const fat64_dirent_t *ents = (const fat64_dirent_t *)sec_buf;
            for (unsigned int i = 0U; i < (f64_bytes_per_sec / sizeof(fat64_dirent_t)); i++) {
                if (ents[i].name[0] == 0x00U) return;
                if (ents[i].name[0] == 0xE5U) continue;
                print_f64_dirent_name(&ents[i]);
            }
        }
        clus = f64_get_next_cluster(clus);
    }
}

int fat64_read_usb_file(const char *name83, uint8_t *buf, uint32_t max_len) {
    if (!name83 || !buf || max_len == 0U) return -1;
    if (!f64_mounted && fat64_mount_usb() != 0) return -1;

    uint8_t target[11];
    format_name_83(name83, target);

    int found = 0;
    uint64_t start_clus = 0ULL;
    uint64_t file_size = 0ULL;

    uint64_t clus = f64_root_clus;
    while (clus >= 2ULL && clus < FAT64_EOC && !found) {
        uint64_t base = f64_cluster_to_lba(clus);
        for (uint32_t s = 0U; s < f64_secs_per_clus && !found; s++) {
            uint64_t lba = base + s;
            if (lba > 0xFFFFFFFFULL) return -1;
            if (read_dev_sector((uint32_t)lba, sec_buf) != 0) return -1;
            const fat64_dirent_t *ents = (const fat64_dirent_t *)sec_buf;
            for (unsigned int i = 0U; i < (f64_bytes_per_sec / sizeof(fat64_dirent_t)); i++) {
                if (ents[i].name[0] == 0x00U) break;
                if (ents[i].name[0] == 0xE5U) continue;
                if (name11_eq(ents[i].name, target)) {
                    start_clus = ents[i].first_cluster;
                    file_size = ents[i].file_size;
                    found = 1;
                    break;
                }
            }
        }
        clus = f64_get_next_cluster(clus);
    }

    if (!found) return -1;
    uint64_t to_read64 = (file_size < (uint64_t)max_len) ? file_size : (uint64_t)max_len;
    uint32_t to_read = (uint32_t)to_read64;
    uint32_t copied = 0U;
    uint64_t cur = start_clus;

    while (copied < to_read && cur >= 2ULL && cur < FAT64_EOC) {
        uint64_t base = f64_cluster_to_lba(cur);
        for (uint32_t s = 0U; s < f64_secs_per_clus && copied < to_read; s++) {
            uint64_t lba = base + s;
            if (lba > 0xFFFFFFFFULL) return -1;
            if (read_dev_sector((uint32_t)lba, sec_buf) != 0) return -1;
            for (uint32_t b = 0U; b < f64_bytes_per_sec && copied < to_read; b++) {
                buf[copied++] = sec_buf[b];
            }
        }
        cur = f64_get_next_cluster(cur);
    }
    return (int)copied;
}

int fat64_write_usb_file(const char *name83, const uint8_t *buf, uint32_t len) {
    if (!name83 || (!buf && len > 0U)) return -1;
    if (!f64_mounted && fat64_mount_usb() != 0) return -1;

    uint8_t target[11];
    format_name_83(name83, target);

    uint64_t clus_bytes = (uint64_t)f64_bytes_per_sec * (uint64_t)f64_secs_per_clus;
    uint64_t needed = (len == 0U) ? 1ULL : (((uint64_t)len + clus_bytes - 1ULL) / clus_bytes);
    uint64_t first_clus = f64_alloc_cluster();
    if (first_clus < 2ULL) return -1;

    uint64_t prev = first_clus;
    for (uint64_t c = 1ULL; c < needed; c++) {
        uint64_t nxt = f64_alloc_cluster();
        if (nxt < 2ULL) return -1;
        if (f64_set_cluster_entry(prev, nxt) != 0) return -1;
        prev = nxt;
    }
    if (f64_set_cluster_entry(prev, FAT64_EOC) != 0) return -1;

    uint32_t written = 0U;
    uint64_t cur = first_clus;
    for (uint64_t c = 0ULL; c < needed; c++) {
        uint64_t base = f64_cluster_to_lba(cur);
        for (uint32_t s = 0U; s < f64_secs_per_clus; s++) {
            uint64_t lba = base + s;
            if (lba > 0xFFFFFFFFULL) return -1;
            for (uint32_t b = 0U; b < f64_bytes_per_sec; b++) {
                sec_buf[b] = (written < len) ? buf[written++] : 0U;
            }
            if (write_dev_sector((uint32_t)lba, sec_buf) != 0) return -1;
        }
        cur = f64_get_next_cluster(cur);
    }

    uint64_t dclus = f64_root_clus;
    while (dclus >= 2ULL && dclus < FAT64_EOC) {
        uint64_t base = f64_cluster_to_lba(dclus);
        for (uint32_t s = 0U; s < f64_secs_per_clus; s++) {
            uint64_t lba = base + s;
            if (lba > 0xFFFFFFFFULL) return -1;
            if (read_dev_sector((uint32_t)lba, sec_buf) != 0) return -1;
            fat64_dirent_t *ents = (fat64_dirent_t *)sec_buf;
            for (unsigned int i = 0U; i < (f64_bytes_per_sec / sizeof(fat64_dirent_t)); i++) {
                if (ents[i].name[0] == 0x00U || ents[i].name[0] == 0xE5U || name11_eq(ents[i].name, target)) {
                    for (int k = 0; k < 11; k++) ents[i].name[k] = target[k];
                    ents[i].attr = FAT_ATTR_ARCHIVE;
                    ents[i].reserved[0] = 0U;
                    ents[i].reserved[1] = 0U;
                    ents[i].reserved[2] = 0U;
                    ents[i].first_cluster = first_clus;
                    ents[i].file_size = (uint64_t)len;
                    return write_dev_sector((uint32_t)lba, sec_buf);
                }
            }
        }
        dclus = f64_get_next_cluster(dclus);
    }

    return -1;
}

void fat_init(void) {
    fat_mounted = 0;
    fat_type = FAT_TYPE_NONE;
    f64_mounted = 0;
}

int fat_file_exists(const char *filename) {
    uint8_t probe[1];
    if (f64_mounted) {
        return (fat64_read_usb_file(filename, probe, 1U) >= 0) ? 1 : 0;
    }
    return (fat_read_usb_file(filename, probe, 1U) >= 0) ? 1 : 0;
}
