#include <stddef.h>
#include "../include/fs.h"
#include <stdint.h>
#include "../include/spk.h"
#include "../include/memory.h"
#include "../include/terminal.h"

#define SPK_MAX_PKG_BYTES 16384U

#define SPK_MAX_INSTALLED 16

typedef struct {
    int active;
    char name[32];
    char entry_file[32];
    uint32_t payload_size;
} spk_record_t;

static spk_record_t spk_registry[SPK_MAX_INSTALLED];

static int spk_str_eq(const char *a, const char *b) {
    if (!a || !b) return 0;
    size_t idx = 0;
    while (a[idx] != '\0' && b[idx] != '\0') {
        if (a[idx] != b[idx]) return 0;
        idx++;
    }
    return a[idx] == b[idx];
}

static void spk_ensure_loaded(void);

static void spk_record_install(const spk_header_t *hdr) {
    spk_ensure_loaded();
    if (!hdr) return;
    for (int i = 0; i < SPK_MAX_INSTALLED; i++) {
        if (spk_registry[i].active && spk_str_eq(spk_registry[i].entry_file, hdr->entry_file)) {
            spk_registry[i].payload_size = hdr->payload_size;
            return;
        }
    }
    for (int i = 0; i < SPK_MAX_INSTALLED; i++) {
        if (!spk_registry[i].active) {
            spk_registry[i].active = 1;
            for (int j = 0; j < 31; j++) {
                spk_registry[i].name[j] = hdr->name[j];
                spk_registry[i].entry_file[j] = hdr->entry_file[j];
            }
            spk_registry[i].name[31] = '\0';
            spk_registry[i].entry_file[31] = '\0';
            spk_registry[i].payload_size = hdr->payload_size;
            return;
        }
    }
}

static void spk_record_remove(const char *entry_file) {
    spk_ensure_loaded();
    if (!entry_file) return;
    for (int i = 0; i < SPK_MAX_INSTALLED; i++) {
        if (spk_registry[i].active && spk_str_eq(spk_registry[i].entry_file, entry_file)) {
            spk_registry[i].active = 0;
        }
    }
}


static int spk_reg_loaded = 0;

static void spk_save_registry(void) {
    fs_write_file("SPKREG.TXT", (const unsigned char *)spk_registry, (int)sizeof(spk_registry));
}

static void spk_ensure_loaded(void) {
    if (spk_reg_loaded) return;
    spk_reg_loaded = 1;
    int n = fs_read_file("SPKREG.TXT", (unsigned char *)spk_registry, (int)sizeof(spk_registry));
    if (n <= 0) {
        for (int i = 0; i < SPK_MAX_INSTALLED; i++) {
            spk_registry[i].active = 0;
        }
    }
}

void spk_list(void) {
    spk_ensure_loaded();
    int count = 0;
    terminal_print("\n--- INSTALLED SPK1 PACKAGES ---\n");
    for (int i = 0; i < SPK_MAX_INSTALLED; i++) {
        if (spk_registry[i].active) {
            terminal_print("  ");
            terminal_print(spk_registry[i].name[0] ? spk_registry[i].name : "(unnamed)");
            terminal_print(" -> ");
            terminal_print(spk_registry[i].entry_file);
            terminal_print("\n");
            count++;
        }
    }
    if (count == 0) {
        terminal_print("  (none installed yet)\n");
    }
}


extern int fs_read_file(const char *filename, unsigned char *buffer, int max_size);
extern int fs_write_file(const char *filename, const unsigned char *buffer, int size);
extern int fs_delete_file(const char *filename);

static int is_valid_spk_header(const spk_header_t *hdr, size_t total_size) {
if (!hdr || total_size < sizeof(spk_header_t)) {
    return 0;
}
if (hdr->magic[0] != SPK_MAGIC0 ||
    hdr->magic[1] != SPK_MAGIC1 ||
    hdr->magic[2] != SPK_MAGIC2 ||
    hdr->magic[3] != SPK_MAGIC3) {
    terminal_print("[SPK Error] Invalid SPK1 magic bytes.\n");
    return 0;
}
if (hdr->version != SPK_VERSION_1) {
    terminal_print("[SPK Error] Unsupported SPK version.\n");
    return 0;
}
if (hdr->entry_file[0] == '\0') {
    terminal_print("[SPK Error] Missing entry_file in SPK package.\n");
    return 0;
}
if ((uint64_t)hdr->payload_offset > total_size ||
    (uint64_t)hdr->payload_size > total_size - (uint64_t)hdr->payload_offset) {
    terminal_print("[SPK Error] Payload range exceeds package size.\n");
    return 0;
}
return 1;
}

int spk_inspect(const char *pkg_filename, spk_header_t *out_hdr) {
if (!pkg_filename || pkg_filename[0] == '\0') {
    terminal_print("[SPK Error] Invalid package filename.\n");
    return -1;
}

uint8_t *buf = (uint8_t *)kmalloc((unsigned int)SPK_MAX_PKG_BYTES);
if (!buf) {
    terminal_print("[SPK Error] Out of heap memory reading package.\n");
    return -1;
}

int n = fs_read_file(pkg_filename, buf, (int)SPK_MAX_PKG_BYTES);
if (n < (int)sizeof(spk_header_t)) {
    terminal_print("[SPK Error] Package too small or unreadable.\n");
    kfree(buf);
    return -1;
}

const spk_header_t *hdr = (const spk_header_t *)buf;
if (!is_valid_spk_header(hdr, (size_t)n)) {
    kfree(buf);
    return -1;
}

if (out_hdr) {
    *out_hdr = *hdr;
    out_hdr->name[31] = '\0';
    out_hdr->entry_file[31] = '\0';
}

kfree(buf);
return 0;
}

int spk_install(const char *pkg_filename) {
if (!pkg_filename || pkg_filename[0] == '\0') {
    terminal_print("[SPK Error] Invalid package filename.\n");
    return -1;
}

uint8_t *buf = (uint8_t *)kmalloc((unsigned int)SPK_MAX_PKG_BYTES);
if (!buf) {
    terminal_print("[SPK Error] Out of heap memory for SPK install.\n");
    return -1;
}

int n = fs_read_file(pkg_filename, buf, (int)SPK_MAX_PKG_BYTES);
if (n < (int)sizeof(spk_header_t)) {
    terminal_print("[SPK Error] Failed to read package file.\n");
    kfree(buf);
    return -1;
}

spk_header_t hdr = *(const spk_header_t *)buf;
hdr.name[31] = '\0';
hdr.entry_file[31] = '\0';

if (!is_valid_spk_header(&hdr, (size_t)n)) {
    kfree(buf);
    return -1;
}

if (hdr.payload_size > 0U) {
    int written = fs_write_file(hdr.entry_file, buf + hdr.payload_offset, (int)hdr.payload_size);
    if (written < 0) {
        terminal_print("[SPK Error] Failed writing extracted payload file.\n");
        kfree(buf);
        return -1;
    }
}

terminal_print("[SPK] Installed package: ");
terminal_print(hdr.name[0] ? hdr.name : pkg_filename);
terminal_print(" -> ");
terminal_print(hdr.entry_file);
terminal_print("\n");

kfree(buf);
spk_record_install(&hdr);
    spk_save_registry();
return 0;
}

int spk_uninstall(const char *pkg_filename) {
    spk_header_t hdr;
    if (spk_inspect(pkg_filename, &hdr) != 0) {
        return -1;
    }

    int del_status = fs_delete_file(hdr.entry_file);
    if (del_status < 0) {
        terminal_print("[SPK Error] Failed removing entry file: ");
        terminal_print(hdr.entry_file);
        terminal_print("\n");
        return -1;
    }

    spk_record_remove(hdr.entry_file);
    spk_save_registry();
    terminal_print("[SPK] Uninstalled package entry: ");
    terminal_print(hdr.entry_file);
    terminal_print("\n");
    return 0;
}
