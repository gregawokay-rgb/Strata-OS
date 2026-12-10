#ifndef PROCESS_H
#define PROCESS_H

#include "window.h"

#define MAX_PROCESSES 8

typedef struct {
    int pid;
    char name[32];
    int active;
    int cpu_usage;
    int mem_usage;
    Window *win;
} ProcessInfo;

void process_init(void);
int process_register(const char *name, Window *win);
void process_terminate(int pid);
ProcessInfo* process_get_list(void);

#endif
