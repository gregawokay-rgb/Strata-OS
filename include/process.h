#ifndef PROCESS_H
#define PROCESS_H

#include "window.h"
#include "elf_loader.h"

#define MAX_PROCESSES 8

typedef struct {
    int pid;
    char name[32];
    int active;
    int cpu_usage;
    int mem_usage;
    Window *win;
    loaded_elf_t elf;
    int has_elf;
} ProcessInfo;

int process_spawn_elf(const char *name, const uint8_t *image, size_t size, const char *const argv[], Window *win);

void process_init(void);
int process_register(const char *name, Window *win);
void process_terminate(int pid);
ProcessInfo* process_get_list(void);

#endif
