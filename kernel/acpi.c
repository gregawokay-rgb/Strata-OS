#include <stdint.h>
#include "../include/acpi.h"
#include "../include/terminal.h"
#include "../include/vbe.h"

uint32_t pm1a_cnt = 0;

static inline void outw(unsigned short port, unsigned short val) {
    __asm__ __volatile__("outw %0, %1" : : "a"(val), "Nd"(port));
}

static struct rsdp_descriptor* check_rsdp(uint32_t address) {
    struct rsdp_descriptor *desc = (struct rsdp_descriptor *)(uintptr_t)address;

    if (desc->signature[0] == 'R' &&
        desc->signature[1] == 'S' &&
        desc->signature[2] == 'D' &&
        desc->signature[3] == ' ' &&
        desc->signature[4] == 'P' &&
        desc->signature[5] == 'T' &&
        desc->signature[6] == 'R' &&
        desc->signature[7] == ' ') {

        uint8_t sum = 0;
        uint8_t *ptr = (uint8_t *)desc;
        for (int i = 0; i < 20; i++) {
            sum += ptr[i];
        }

        if (sum == 0) {
            return desc;
        }
    }
    return 0;
}

void parse_acpi(struct rsdp_descriptor *rsdp) {
    struct rsdt_descriptor *rsdt = (struct rsdt_descriptor *)(uintptr_t)rsdp->rsdt_address;
    int entries = (rsdt->length - sizeof(struct rsdt_descriptor)) / 4;
    uint32_t *table_ptrs = (uint32_t *)((uint8_t *)rsdt + sizeof(struct rsdt_descriptor));

    for (int i = 0; i < entries; i++) {
        struct fadt_descriptor *fadt = (struct fadt_descriptor *)(uintptr_t)table_ptrs[i];
        if (fadt->signature[0] == 'F' && fadt->signature[1] == 'A' &&
            fadt->signature[2] == 'C' && fadt->signature[3] == 'P') {
            pm1a_cnt = fadt->pm1a_cnt_blk;
            terminal_print("[ACPI] Found FACP (FADT) table!\n");
            break;
        }
    }
}

void acpi_init(void) {
    terminal_print("[ACPI] Scanning for RSDP signature...\n");

    struct rsdp_descriptor *rsdp = 0;

    uint16_t ebda_segment = 0;
    __asm__ __volatile__("movw 0x040E, %0" : "=r"(ebda_segment));
    uint32_t ebda_address = (uint32_t)(ebda_segment << 4);

    if (ebda_address >= 0x400 && ebda_address < 0x9FC00) {
        for (uint32_t addr = ebda_address; addr < ebda_address + 1024; addr += 16) {
            rsdp = check_rsdp(addr);
            if (rsdp) {
                terminal_print("[ACPI] Found RSDP in EBDA!\n");
                parse_acpi(rsdp);
                return;
            }
        }
    }

    for (uint32_t addr = 0x000E0000; addr < 0x000FFFFF; addr += 16) {
        rsdp = check_rsdp(addr);
        if (rsdp) {
            terminal_print("[ACPI] Found RSDP in BIOS ROM area!\n");
            parse_acpi(rsdp);
            return;
        }
    }

    terminal_print("[ACPI] Warning: RSDP descriptor not found.\n");
}

static void blank_screen_black(void) {
    uint32_t *fb = (uint32_t *)vbe_get_framebuffer();
    uint32_t pitch = vbe_get_pitch();
    if (!fb || pitch == 0) return;

    for (uint32_t y = 0; y < 1080; y++) {
        for (uint32_t x = 0; x < 1920; x++) {
            fb[y * pitch + x] = 0xFF000000;
        }
    }
    vbe_swap_buffers();
}

void acpi_poweroff(void) {
    terminal_print("[ACPI] Powering off Strata OS...\n");
    blank_screen_black();

    if (pm1a_cnt != 0) {
        outw((uint16_t)pm1a_cnt, (5 << 10) | (1 << 13));
    }

    /* QEMU PIIX4 and ICH9/q35 ACPI PM / shutdown ports */
    outw(0xB004, 0x2000);
    outw(0x0604, 0x2000);

    while (1) {
        __asm__ __volatile__("cli; hlt");
    }
}
