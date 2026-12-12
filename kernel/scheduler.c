#include <stdint.h>
#include "../include/scheduler.h"
#include "../include/terminal.h"

static task_t task_pool[MAX_TASKS];
static task_t *current_task = 0;
static int next_task_id = 1;

extern void switch_to(cpu_regs_t *old_regs, cpu_regs_t *new_regs);

static inline void outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static void serial_log(const char *str) {
    while (*str) {
        while ((inb(0x3F8 + 5) & 0x20) == 0);
        outb(0x3F8, *str++);
    }
}

task_t* get_task_pool(void) {
    return task_pool;
}

#define PIT_FREQ 1193180
#define TARGET_FREQ 100

void pit_init(void) {
    unsigned int divisor = PIT_FREQ / TARGET_FREQ;
    outb(0x43, 0x36);
    outb(0x40, (unsigned char)(divisor & 0xFF));
    outb(0x40, (unsigned char)((divisor >> 8) & 0xFF));
}

void scheduler_init(void) {
    pit_init();
    for (int i = 0; i < MAX_TASKS; i++) {
        task_pool[i].id = 0;
        task_pool[i].run_ticks = 0;
        task_pool[i].state = TASK_TERMINATED;
        task_pool[i].next = 0;
    }

    task_pool[0].id = next_task_id++;
    task_pool[0].state = TASK_RUNNING;
    task_pool[0].run_ticks = 1;
    current_task = &task_pool[0];

    terminal_print("[Scheduler] Multitasking engine & context switcher initialized.\n");
    serial_log("[Scheduler] Multitasking engine & context switcher initialized.\n");
}

int task_create(void (*entry_point)(void)) {
    if (!entry_point || !current_task) return -1;

    int idx = -1;
    for (int i = 0; i < MAX_TASKS; i++) {
        if (task_pool[i].state == TASK_TERMINATED) {
            idx = i;
            break;
        }
    }

    if (idx == -1) return -1;

    task_t *t = &task_pool[idx];
    t->id = next_task_id++;
    t->state = TASK_READY;

    uintptr_t raw_top = (uintptr_t)&t->kernel_stack[1024];
    uintptr_t aligned_top = raw_top & ~0xFULL;
    aligned_top -= 8; /* 16-byte aligned once `ret` pops entry_point */
    *(uint64_t *)aligned_top = (uint64_t)(uintptr_t)entry_point;

    t->regs.rsp = (unsigned long)aligned_top;
    t->regs.rbp = (unsigned long)aligned_top;
    t->regs.rbx = 0;
    t->regs.r12 = 0;
    t->regs.r13 = 0;
    t->regs.r14 = 0;
    t->regs.r15 = 0;

    t->next = current_task->next ? current_task->next : t;
    current_task->next = t;

    return t->id;
}

void yield(void) {
    schedule();
}

void schedule(void) {
    if (!current_task || !current_task->next) return;

    task_t *prev = current_task;
    task_t *candidate = current_task->next;

    for (int scanned = 0; scanned < MAX_TASKS; scanned++) {
        if (candidate->state == TASK_READY && candidate != prev) {
            current_task = candidate;
            current_task->state = TASK_RUNNING;
            current_task->run_ticks++;
            if (prev->state == TASK_RUNNING) {
                prev->state = TASK_READY;
            }
            switch_to(&prev->regs, &candidate->regs);
            return;
        }
        candidate = candidate->next ? candidate->next : current_task;
    }
}
