#ifndef SCHEDULER_H
#define SCHEDULER_H

void scheduler_init(void);
void task_create(void (*entry)(void));
void yield(void);

#endif
