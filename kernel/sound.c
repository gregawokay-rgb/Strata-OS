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

static int g_sound_muted = 0;
static int g_sound_volume = 100;

void sound_set_muted(int muted) {
    g_sound_muted = muted ? 1 : 0;
    if (g_sound_muted) {
        unsigned char tmp = inb(0x61) & 0xFC;
        outb(0x61, tmp);
    }
}

int sound_is_muted(void) {
    return g_sound_muted;
}

int sound_toggle_mute(void) {
    sound_set_muted(!g_sound_muted);
    return g_sound_muted;
}

void sound_set_volume(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    g_sound_volume = percent;
    if (g_sound_volume == 0) {
        sound_set_muted(1);
    }
}

int sound_get_volume(void) {
    return g_sound_muted ? 0 : g_sound_volume;
}

void sound_play_tone(unsigned int frequency, unsigned int duration_ms) {
    if (g_sound_muted || g_sound_volume <= 0 || frequency == 0) {
        pit_sleep(duration_ms);
        return;
    }

    unsigned int scaled_ms = (duration_ms * (unsigned int)g_sound_volume) / 100U;
    if (scaled_ms == 0) scaled_ms = 1;

    unsigned int div = 1193180 / frequency;
    outb(0x43, 0xB6);
    outb(0x42, (unsigned char)(div & 0xFF));
    outb(0x42, (unsigned char)(div >> 8));

    unsigned char tmp = inb(0x61);
    if ((tmp & 3) != 3) {
        outb(0x61, tmp | 3);
    }

    pit_sleep(scaled_ms);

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

void sound_play_click(void) {
    sound_play_tone(880, 25);
}

void sound_play_notify(void) {
    sound_play_tone(784, 80);
    pit_sleep(30);
    sound_play_tone(1046, 120);
}

void sound_play_melody(const unsigned int *freqs, const unsigned int *durations_ms, int count) {
    if (!freqs || !durations_ms || count <= 0) return;
    for (int i = 0; i < count; i++) {
        sound_play_tone(freqs[i], durations_ms[i]);
        if (i + 1 < count) {
            pit_sleep(20);
        }
    }
}
