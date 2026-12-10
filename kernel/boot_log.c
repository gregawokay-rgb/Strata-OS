#include <stdint.h>

// Safe boot log that avoids writing to legacy 0xB8000 text buffer if graphics are active
void run_verbose_boot_sequence(void) {
    // Print to serial COM1 only, avoiding VGA text buffer corruption in 32-bit LFB mode
    unsigned short port = 0x3F8;
    // Simple serial output loop
    const char *msg = "Strata OS Booting (Graphical LFB Mode)...\n";
    for (int i = 0; msg[i] != '\0'; i++) {
        __asm__ __volatile__("outb %0, %1" : : "a"((unsigned char)msg[i]), "Nd"(port));
    }
}
