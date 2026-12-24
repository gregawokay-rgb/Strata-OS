#include <stddef.h>

extern int main(int argc, char **argv);
extern void sys_exit(int code);

void _start(void) {
    char *empty_argv[] = { NULL };
    int rc = main(0, empty_argv);
    sys_exit(rc);
}
