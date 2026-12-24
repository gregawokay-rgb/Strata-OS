#ifndef ELF_H
#define ELF_H

#include <stdint.h>

typedef uint64_t Elf64_Addr;
typedef uint64_t Elf64_Off;
typedef uint16_t Elf64_Half;
typedef uint32_t Elf64_Word;
typedef int32_t  Elf64_Sword;
typedef uint64_t Elf64_Xword;
typedef int64_t  Elf64_Sxword;

#define EI_NIDENT     16
#define ELFMAG0       0x7F
#define ELFMAG1       'E'
#define ELFMAG2       'L'
#define ELFMAG3       'F'
#define ELFCLASS64    2
#define ELFDATA2LSB   1
#define EV_CURRENT    1
#define ET_EXEC       2
#ifndef EM_X86_64
#define EM_X86_64     62
#endif

#define PT_NULL       0U
#define PT_LOAD       1U

#define PF_X          0x1U
#define PF_W          0x2U
#define PF_R          0x4U

typedef struct {
unsigned char e_ident[EI_NIDENT];
Elf64_Half    e_type;
Elf64_Half    e_machine;
Elf64_Word    e_version;
Elf64_Addr    e_entry;
Elf64_Off     e_phoff;
Elf64_Off     e_shoff;
Elf64_Word    e_flags;
Elf64_Half    e_ehsize;
Elf64_Half    e_phentsize;
Elf64_Half    e_phnum;
Elf64_Half    e_shentsize;
Elf64_Half    e_shnum;
Elf64_Half    e_shstrndx;
} Elf64_Ehdr;

typedef struct {
Elf64_Word    p_type;
Elf64_Word    p_flags;
Elf64_Off     p_offset;
Elf64_Addr    p_vaddr;
Elf64_Addr    p_paddr;
Elf64_Xword   p_filesz;
Elf64_Xword   p_memsz;
Elf64_Xword   p_align;
} Elf64_Phdr;

int elf_load_executable(const char* filename);
int elf_run_executable(const char* filename);

#endif
