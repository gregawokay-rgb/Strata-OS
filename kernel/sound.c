#include "../include/sound.h"

static inline void outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static void pit_sleep(unsigned int milliseconds) {
    for (volatile unsigned int i = 0; i < milliseconds * 10000; i++) {
        __asm__ __volatile__("nop");
    }
}

void sound_play_tone(unsigned int frequency, unsigned int duration_ms) {
    if (frequency == 0) {
        pit_sleep(duration_ms);
        return;
    }

    unsigned int div = 1193180 / frequency;
    outb(0x43, 0xB6);
    outb(0x42, (unsigned char)(div & 0xFF));
    outb(0x42, (unsigned char)(div >> 8));

    unsigned char tmp = inb(0x61);
    if ((tmp & 3) != 3) {
        outb(0x61, tmp | 3);
    }

    pit_sleep(duration_ms);

    tmp = inb(0x61) & 0xFC;
    outb(0x61, tmp);
}

void sound_play_startup_chime(void) {
    sound_play_tone(523, 120); // C5
    sound_play_tone(659, 120); // E5
    sound_play_tone(784, 180); // G5
    sound_play_tone(1046, 300);// C6
}

void sound_play_error_beep(void) {
    sound_play_tone(300, 100);
    pit_sleep(50);
    sound_play_tone(200, 150);
}
