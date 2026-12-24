#include "syscall.h"

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    u_print("[user/test_compat] Starting userland compatibility test\n");
    long pid = u_getpid();
    (void)pid;

    int fd = u_open("/dev/strata_info", 0);
    if (fd >= 0) {
        char buf[128];
        long n = u_read(fd, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            u_print("[user/test_compat] /dev/strata_info: ");
            u_write(1, buf, (size_t)n);
        }
        u_close(fd);
    } else {
        u_print("[user/test_compat] /dev/strata_info open failed\n");
    }

    u_yield();
    u_print("[user/test_compat] Exiting cleanly\n");
    return 0;
}
