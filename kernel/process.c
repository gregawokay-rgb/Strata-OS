#include "../include/process.h"

static ProcessInfo process_table[MAX_PROCESSES];

static void proc_zero_elf(ProcessInfo *p) {
    p->has_elf = 0;
    p->elf.aspace = 0;
    p->elf.entry = 0;
    p->elf.user_stack_top = 0;
    p->elf.brk_start = 0;
    p->elf.argc = 0;
}

void process_init(void) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        process_table[i].active = 0;
        process_table[i].pid = i;
        process_table[i].cpu_usage = 0;
        process_table[i].mem_usage = 0;
        process_table[i].name[0] = '\0';
        process_table[i].win = 0;
        proc_zero_elf(&process_table[i]);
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
            proc_zero_elf(&process_table[i]);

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

int process_spawn_elf(const char *name, const uint8_t *image, size_t size,
                      const char *const argv[], Window *win) {
    loaded_elf_t loaded;
    if (elf_load_image(image, size, argv, &loaded) != 0) {
        return -1;
    }

    int pid = process_register(name, win);
    if (pid < 0) {
        elf_unload_image(&loaded);
        return -1;
    }

    process_table[pid].elf = loaded;
    process_table[pid].has_elf = 1;
    if (loaded.aspace) {
        aspace_activate(loaded.aspace);
    }
    return pid;
}

void process_terminate(int pid) {
    if (pid >= 0 && pid < MAX_PROCESSES) {
        if (process_table[pid].win) {
            process_table[pid].win->visible = 0;
            process_table[pid].win->active = 0;
        }
        if (process_table[pid].has_elf) {
            elf_unload_image(&process_table[pid].elf);
        }
        proc_zero_elf(&process_table[pid]);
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
