/* kernel/keyboard.c - Robust PS/2 Keyboard Driver with Shift & Caps Lock */
#include "../include/keyboard.h"

#define KEYBOARD_STATUS_PORT 0x64
#define KEYBOARD_DATA_PORT   0x60

static int shift_pressed = 0;
static int caps_lock_active = 0;

// Unshifted US QWERTY Scancode Set 1
static unsigned char scancode_ascii[128] = {
    0,  27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0, ' ', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '-', 0, 0, 0, '+', 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

// Shifted US QWERTY Scancode Set 1
static unsigned char scancode_ascii_shift[128] = {
    0,  27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~',
    0, '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,
    '*', 0, ' ', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '-', 0, 0, 0, '+', 0, 0, 0, 0, 0, 0, 0, 0
};

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

void keyboard_init(void) {
    if (inb(KEYBOARD_STATUS_PORT) & 1) {
        inb(KEYBOARD_DATA_PORT);
    }
}

char keyboard_read_char(void) {
    unsigned char status = inb(KEYBOARD_STATUS_PORT);

    // Check if output buffer is full (Bit 0 = 1)
    if (status & 0x01) {
        // STRICT FILTER: If Bit 5 is 1, this byte belongs to the MOUSE. Ignore here!
        if (status & 0x20) {
            return 0;
        }

        unsigned char scancode = inb(KEYBOARD_DATA_PORT);

        // Handle Shift press (Left Shift: 0x2A, Right Shift: 0x36)
        if (scancode == 0x2A || scancode == 0x36) {
            shift_pressed = 1;
            return 0;
        }
        // Handle Shift release (Left Shift release: 0xAA, Right Shift release: 0xB6)
        if (scancode == 0xAA || scancode == 0xB6) {
            shift_pressed = 0;
            return 0;
        }

        // Handle Caps Lock toggle on make (0x3A)
        if (scancode == 0x3A) {
            caps_lock_active = !caps_lock_active;
            return 0;
        }

        // Ignore other key releases (high bit set)
        if (!(scancode & 0x80) && scancode < 128) {
            unsigned char base = scancode_ascii[scancode];
            unsigned char shifted = scancode_ascii_shift[scancode];

            // If it's an alphabetic letter (a-z), uppercase if shift XOR caps lock
            if ((base >= 'a' && base <= 'z')) {
                return (shift_pressed ^ caps_lock_active) ? shifted : base;
            }

            // For numbers and symbols, strictly use shift_pressed
            return shift_pressed ? shifted : base;
        }
    }
    return 0;
}
