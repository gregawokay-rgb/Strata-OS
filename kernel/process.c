#include "../include/process.h"

static ProcessInfo process_table[MAX_PROCESSES];

void process_init(void) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        process_table[i].active = 0;
        process_table[i].pid = i;
        process_table[i].cpu_usage = 0;
        process_table[i].mem_usage = 0;
        process_table[i].name[0] = '\0';
        process_table[i].win = 0;
    }
}

int process_register(const char *name, Window *win) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (!process_table[i].active) {
            process_table[i].active = 1;
            process_table[i].pid = i;
            process_table[i].cpu_usage = (i == 0) ? 5 : 1;
            process_table[i].mem_usage = 1024 + (i * 256);
            process_table[i].win = win;

            int j = 0;
            while (name && name[j] && j < 31) {
                process_table[i].name[j] = name[j];
                j++;
            }
            process_table[i].name[j] = '\0';
            return i;
        }
    }
    return -1;
}

void process_terminate(int pid) {
    if (pid >= 0 && pid < MAX_PROCESSES) {
        if (process_table[pid].win) {
            process_table[pid].win->visible = 0;
            process_table[pid].win->active = 0;
        }
        process_table[pid].active = 0;
        process_table[pid].cpu_usage = 0;
        process_table[pid].mem_usage = 0;
        process_table[pid].name[0] = '\0';
        process_table[pid].win = 0;
    }
}

ProcessInfo* process_get_list(void) {
    return process_table;
}
