#include "../include/rtc.h"

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static int rtc_is_updating(void) {
    outb(0x70, 0x0A);
    return (inb(0x71) & 0x80) != 0;
}

static unsigned char get_rtc_register(int reg) {
    outb(0x70, (unsigned char)(reg & 0x7F));
    return inb(0x71);
}

static unsigned char bcd_to_bin(unsigned char val, unsigned char is_binary) {
    if (is_binary) return val;
    return (unsigned char)((val & 0x0F) + ((val >> 4) * 10));
}

static void rtc_read_raw(unsigned char *sec, unsigned char *min, unsigned char *hour, unsigned char *status_b) {
    while (rtc_is_updating()) {}
    *sec = get_rtc_register(0x00);
    *min = get_rtc_register(0x02);
    *hour = get_rtc_register(0x04);
    *status_b = get_rtc_register(0x0B);
}

void rtc_get_time(int *hours, int *minutes, int *seconds) {
    if (!hours || !minutes || !seconds) return;

    unsigned char s1, m1, h1, b1;
    unsigned char s2, m2, h2, b2;

    rtc_read_raw(&s1, &m1, &h1, &b1);
    do {
        s2 = s1;
        m2 = m1;
        h2 = h1;
        b2 = b1;
        rtc_read_raw(&s1, &m1, &h1, &b1);
    } while (s1 != s2 || m1 != m2 || h1 != h2 || b1 != b2);

    unsigned char is_binary = (b2 & 0x04) != 0;
    unsigned char is_24h = (b2 & 0x02) != 0;
    unsigned char pm_flag = (!is_24h && (h2 & 0x80)) != 0;

    unsigned char sec_bin = bcd_to_bin(s2, is_binary);
    unsigned char min_bin = bcd_to_bin(m2, is_binary);
    unsigned char hr_bin = bcd_to_bin((unsigned char)(h2 & 0x7F), is_binary);

    if (!is_24h) {
        if (hr_bin == 12) {
            hr_bin = pm_flag ? 12 : 0;
        } else if (pm_flag) {
            hr_bin = (unsigned char)(hr_bin + 12);
        }
    }

    *seconds = (int)sec_bin;
    *minutes = (int)min_bin;
    *hours = (int)hr_bin;
}
