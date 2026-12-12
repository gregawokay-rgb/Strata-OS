#ifndef SCHEDULER_H
#define SCHEDULER_H

#define MAX_TASKS 8

typedef struct cpu_regs {
    unsigned long rbx;
    unsigned long rsp;
    unsigned long rbp;
    unsigned long r12;
    unsigned long r13;
    unsigned long r14;
    unsigned long r15;
} __attribute__((packed)) cpu_regs_t;

typedef enum {
    TASK_TERMINATED = 0,
    TASK_READY,
    TASK_RUNNING
} task_state_t;

typedef struct task {
    int id;
    unsigned long run_ticks;
    task_state_t state;
    cpu_regs_t regs;
    unsigned long kernel_stack[1024];
    struct task *next;
} task_t;

void scheduler_init(void);
int task_create(void (*entry_point)(void));
void yield(void);
void schedule(void);
task_t* get_task_pool(void);

#endif
