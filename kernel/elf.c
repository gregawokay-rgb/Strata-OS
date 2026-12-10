#include <stdint.h>
#include "../include/elf.h"
#include "../include/terminal.h"

extern int fs_read_file(const char *filename, unsigned char *buffer, int max_size);

int elf_load_executable(const char* filename) {
    if (!filename) {
        terminal_print("[ELF Error] Null filename.\n");
        return -1;
    }

    terminal_print("[ELF] Loading binary: ");
    terminal_print(filename);
    terminal_print("\n");

    static unsigned char file_buffer[32768];
    int bytes_read = fs_read_file(filename, file_buffer, (int)sizeof(file_buffer));

    if (bytes_read < (int)sizeof(Elf32_Ehdr)) {
        terminal_print("[ELF Error] File too small or unreadable.\n");
        return -1;
    }

    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)file_buffer;
    if (ehdr->e_ident[0] != 0x7F ||
        ehdr->e_ident[1] != 'E'  ||
        ehdr->e_ident[2] != 'L'  ||
        ehdr->e_ident[3] != 'F') {
        terminal_print("[ELF Error] Invalid ELF magic number.\n");
        return -1;
    }

    uint64_t ph_table_end = (uint64_t)ehdr->e_phoff +
                          (uint64_t)ehdr->e_phnum * (uint64_t)sizeof(Elf32_Phdr);
    if (ph_table_end > (uint64_t)bytes_read) {
        terminal_print("[ELF Error] Program headers exceed file buffer.\n");
        return -1;
    }

    terminal_print("[ELF] Valid ELF header and program table bounds verified.\n");

    Elf32_Phdr *phdr = (Elf32_Phdr *)(file_buffer + ehdr->e_phoff);
    for (int i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_LOAD) {
            uint64_t seg_end = (uint64_t)phdr[i].p_offset + (uint64_t)phdr[i].p_filesz;
            if (seg_end > (uint64_t)bytes_read || phdr[i].p_memsz < phdr[i].p_filesz) {
                terminal_print("[ELF Error] Invalid segment size or offset.\n");
                return -1;
            }

            unsigned char *dest = (unsigned char *)(uintptr_t)phdr[i].p_vaddr;
            unsigned char *src = file_buffer + phdr[i].p_offset;

            for (unsigned int j = 0; j < phdr[i].p_filesz; j++) {
                dest[j] = src[j];
            }

            for (unsigned int j = phdr[i].p_filesz; j < phdr[i].p_memsz; j++) {
                dest[j] = 0;
            }
        }
    }

    terminal_print("[ELF] All loadable segments loaded successfully.\n");
    return 0;
}
