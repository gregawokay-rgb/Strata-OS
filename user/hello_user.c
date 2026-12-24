#include <stddef.h>

extern long sys_write(int fd, const void *buf, size_t len);

static size_t c_strlen(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') n++;
    return n;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    const char *line = "Hello from Strata userland!\n";
    sys_write(1, line, c_strlen(line));
    return 0;
}
