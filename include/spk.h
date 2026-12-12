#ifndef SPK_H
#define SPK_H

#include <stddef.h>
#include <stdint.h>

#define SPK_MAGIC0      'S'
#define SPK_MAGIC1      'P'
#define SPK_MAGIC2      'K'
#define SPK_MAGIC3      '1'
#define SPK_VERSION_1   1U

#define SPK_FLAG_RING3_ELF 0x0001U
#define SPK_FLAG_AUTOSTART 0x0002U

typedef struct __attribute__((packed)) {
char     magic[4];
uint16_t version;
uint16_t flags;
char     name[32];
char     entry_file[32];
uint32_t payload_offset;
uint32_t payload_size;
} spk_header_t;

int spk_inspect(const char *pkg_filename, spk_header_t *out_hdr);
int spk_install(const char *pkg_filename);
int spk_uninstall(const char *pkg_filename);
void spk_list(void);

#endif
