#ifndef STRATA_ELF_LOADER_H
#define STRATA_ELF_LOADER_H

#include <stdint.h>
#include <stddef.h>
#include "mm.h"

#define ELF_MAGIC_0      0x7FU
#define ELF_MAGIC_1      'E'
#define ELF_MAGIC_2      'L'
#define ELF_MAGIC_3      'F'
#define ELF_CLASS_64     2U
#define ELF_DATA_2LSB    1U
#define EM_X86_64        62U
#define PT_LOAD_TYPE     1U

#define PF_X_FLAG        0x1U
#define PF_W_FLAG        0x2U
#define PF_R_FLAG        0x4U

typedef struct __attribute__((packed)) {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} elf64_ehdr_t;

typedef struct __attribute__((packed)) {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} elf64_phdr_t;

typedef struct {
    address_space_t *aspace;
    uintptr_t        entry;
    uintptr_t        user_stack_top;
    uintptr_t        brk_start;
    int              argc;
} loaded_elf_t;

int elf_load_image(const uint8_t *image, size_t size,
                   const char *const argv[], loaded_elf_t *out);
void elf_unload_image(loaded_elf_t *loaded);

#endif
