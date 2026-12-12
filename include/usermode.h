#ifndef USERMODE_H
#define USERMODE_H

#include <stdint.h>

void switch_to_user_mode(void);
void usermode_enter(uint64_t entry_rip, uint64_t user_rsp);
void syscall_init(void);

#endif
