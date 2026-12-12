#include <stddef.h>
#include "../include/process.h"
#include <stdint.h>
#include "../include/elf.h"
#include "../include/memory.h"
#include "../include/terminal.h"
#include "../include/usermode.h"

#define ELF_MAX_FILE_BYTES 12288U
#define ELF_USER_STACK_BYTES 8192U

extern int fs_read_file(const char *filename, unsigned char *buffer, int max_size);

static uint8_t elf_user_stack[ELF_USER_STACK_BYTES] __attribute__((aligned(16)));

static int is_valid_elf64_header(const Elf64_Ehdr *ehdr, size_t file_size) {
    if (!ehdr || file_size < sizeof(Elf64_Ehdr)) {
        return 0;
    }
    if (ehdr->e_ident[0] != ELFMAG0 ||
        ehdr->e_ident[1] != ELFMAG1 ||
        ehdr->e_ident[2] != ELFMAG2 ||
        ehdr->e_ident[3] != ELFMAG3) {
        terminal_print("[ELF Error] Invalid ELF magic.\n");
        return 0;
    }
    if (ehdr->e_ident[4] != ELFCLASS64 || ehdr->e_ident[5] != ELFDATA2LSB) {
        terminal_print("[ELF Error] Unsupported ELF class/endianness (expected 64-bit little-endian).\n");
        return 0;
    }
    if (ehdr->e_type != ET_EXEC || ehdr->e_machine != EM_X86_64) {
        terminal_print("[ELF Error] Unsupported ELF type or machine (expected x86-64 executable).\n");
        return 0;
    }
    if (ehdr->e_phentsize < sizeof(Elf64_Phdr) || ehdr->e_phnum == 0) {
        terminal_print("[ELF Error] Invalid program header table metadata.\n");
        return 0;
    }
    if (ehdr->e_phoff > file_size ||
        (uint64_t)ehdr->e_phnum > (file_size - ehdr->e_phoff) / ehdr->e_phentsize) {
        terminal_print("[ELF Error] Program headers exceed file bounds.\n");
        return 0;
    }
    return 1;
}

int elf_load_executable(const char* filename) {
    if (!filename || filename[0] == '\0') {
        terminal_print("[ELF Error] Invalid or empty filename.\n");
        return -1;
    }

    terminal_print("[ELF] Loading ELF64 binary: ");
    terminal_print(filename);
    terminal_print("\n");

    uint8_t *file_buf = (uint8_t *)kmalloc((unsigned int)ELF_MAX_FILE_BYTES);
    if (!file_buf) {
        terminal_print("[ELF Error] Out of heap memory for ELF buffer.\n");
        return -1;
    }

    int bytes_read = fs_read_file(filename, file_buf, (int)ELF_MAX_FILE_BYTES);
    if (bytes_read <= 0) {
        terminal_print("[ELF Error] Could not read file from filesystem.\n");
        kfree(file_buf);
        return -1;
    }

    size_t total_size = (size_t)bytes_read;
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)file_buf;
    if (!is_valid_elf64_header(ehdr, total_size)) {
        kfree(file_buf);
        return -1;
    }

    int load_count = 0;
    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        const Elf64_Phdr *phdr = (const Elf64_Phdr *)(file_buf + ehdr->e_phoff + ((size_t)i * ehdr->e_phentsize));
        if (phdr->p_type != PT_LOAD) {
            continue;
        }

        if (phdr->p_offset > total_size || phdr->p_filesz > total_size - phdr->p_offset) {
            terminal_print("[ELF Error] Segment file range out of bounds.\n");
            kfree(file_buf);
            return -1;
        }
        if (phdr->p_memsz < phdr->p_filesz || phdr->p_vaddr == 0ULL) {
            terminal_print("[ELF Error] Invalid segment memory size or virtual address.\n");
            kfree(file_buf);
            return -1;
        }

        uint8_t *dest = (uint8_t *)(uintptr_t)phdr->p_vaddr;
        const uint8_t *src = file_buf + phdr->p_offset;

        for (uint64_t j = 0; j < phdr->p_filesz; j++) {
            dest[j] = src[j];
        }
        for (uint64_t j = phdr->p_filesz; j < phdr->p_memsz; j++) {
            dest[j] = 0;
        }
        load_count++;
    }

    kfree(file_buf);

    if (load_count == 0) {
        terminal_print("[ELF Error] No PT_LOAD segments found.\n");
        return -1;
    }

    terminal_print("[ELF] ELF64 executable validated and segments loaded.\n");
    return 0;
}

int elf_run_executable(const char* filename) {
    if (!filename || filename[0] == '\0') {
        terminal_print("[ELF Error] Cannot run empty filename.\n");
        return -1;
    }

    if (elf_load_executable(filename) != 0) {
        return -1;
    }

    uint8_t *hdr_buf = (uint8_t *)kmalloc(sizeof(Elf64_Ehdr));
    if (!hdr_buf) {
        terminal_print("[ELF Error] Out of heap memory reading entry header.\n");
        return -1;
    }

    int n = fs_read_file(filename, hdr_buf, (int)sizeof(Elf64_Ehdr));
    if (n < (int)sizeof(Elf64_Ehdr)) {
        terminal_print("[ELF Error] Short read on ELF64 header.\n");
        kfree(hdr_buf);
        return -1;
    }

    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)hdr_buf;
    uint64_t entry_addr = ehdr->e_entry;
    kfree(hdr_buf);

    if (entry_addr == 0ULL) {
        terminal_print("[ELF Error] ELF64 entry point is NULL.\n");
        return -1;
    }

    int pid = process_register(filename, 0);
    uint64_t user_rsp = (uint64_t)(uintptr_t)(elf_user_stack + sizeof(elf_user_stack));
    terminal_print("[ELF] Entering Ring 3 at ELF64 entry point...\n");
    usermode_enter(entry_addr, user_rsp);
    if (pid > 0) {
        process_terminate(pid);
    }
    return 0;
}
