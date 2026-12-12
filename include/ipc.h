#ifndef IPC_H
#define IPC_H

#include <stddef.h>
#include <stdint.h>

#define IPC_MAILBOXES     8
#define IPC_QUEUE_DEPTH   16
#define IPC_MSG_MAX_BYTES 128

typedef struct {
int sender_pid;
uint32_t type;
uint16_t len;
uint8_t data[IPC_MSG_MAX_BYTES];
} ipc_msg_t;

void ipc_init(void);
int ipc_send(int dest_pid, int sender_pid, uint32_t type, const void *buf, size_t len);
int ipc_recv(int target_pid, ipc_msg_t *out_msg);
int ipc_pending(int target_pid);

#endif
