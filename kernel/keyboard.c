#include "../include/window.h"

#define KEY_QUEUE_SIZE 32

static char key_queue[KEY_QUEUE_SIZE];
static volatile int key_head = 0;
static volatile int key_tail = 0;
static int ctrl_pressed = 0;
static int shift_pressed = 0;
static int e0_prefix = 0;

static const char scancode_ascii_normal[] = {
    0,  27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0, ' ', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    '7', '8', '9', '-', '4', '5', '6', '+', '1', '2', '3', '0', '.'
};

static const char scancode_ascii_shift[] = {
    0,  27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~',
    0, '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,
    '*', 0, ' ', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    '7', '8', '9', '-', '4', '5', '6', '+', '1', '2', '3', '0', '.'
};

static inline unsigned long long irq_save_disable(void) {
    unsigned long long flags;
    __asm__ __volatile__("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void irq_restore(unsigned long long flags) {
    __asm__ __volatile__("pushq %0; popfq" : : "r"(flags) : "memory", "cc");
}

static inline unsigned char keyboard_inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void keyboard_outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static void key_push(char c) {
    if (c == 0) return;
    unsigned long long flags = irq_save_disable();
    int next = (key_head + 1) % KEY_QUEUE_SIZE;
    if (next != key_tail) {
        key_queue[key_head] = c;
        key_head = next;
    }
    irq_restore(flags);
}

void keyboard_init(void) {
    key_head = 0;
    key_tail = 0;
    ctrl_pressed = 0;
    shift_pressed = 0;
}

void poll_keyboard(void) {
    unsigned char status = keyboard_inb(0x64);
    if ((status & 0x01) && !(status & 0x20)) {
        unsigned char scancode = keyboard_inb(0x60);

        if (scancode == 0x2A || scancode == 0x36) {
            shift_pressed = 1;
            return;
        } else if (scancode == 0xAA || scancode == 0xB6) {
            shift_pressed = 0;
            return;
        }

        if (scancode == 0x1D) {
            ctrl_pressed = 1;
            return;
        } else if (scancode == 0x9D) {
            ctrl_pressed = 0;
            return;
        }

        if (scancode == 0xE0) {
        e0_prefix = 1;
        return;
    }
    if (e0_prefix) {
        e0_prefix = 0;
        if (!(scancode & 0x80)) {
            if (scancode == 0x1C) key_push('\n');
            else if (scancode == 0x4B) key_push((char)0x11);
            else if (scancode == 0x4D) key_push((char)0x12);
            else if (scancode == 0x48) key_push((char)0x13);
            else if (scancode == 0x50) key_push((char)0x14);
        }
        return;
    }
    if (!(scancode & 0x80)) {
            if (scancode < sizeof(scancode_ascii_normal)) {
                char c = shift_pressed ? scancode_ascii_shift[scancode] : scancode_ascii_normal[scancode];
                if (ctrl_pressed && (c == 's' || c == 'S')) {
                    key_push((char)19);
                } else if (!ctrl_pressed) {
                    key_push(c);
                }
            }
        }
    }
}

void keyboard_handler_main(void) {
    poll_keyboard();
    keyboard_outb(0x20, 0x20);
}

char get_last_keypress(void) {
    unsigned long long flags = irq_save_disable();
    if (key_head == key_tail) {
        irq_restore(flags);
        return 0;
    }
    char c = key_queue[key_tail];
    key_tail = (key_tail + 1) % KEY_QUEUE_SIZE;
    irq_restore(flags);
    return c;
}

int is_ctrl_pressed(void) {
    return ctrl_pressed;
}
