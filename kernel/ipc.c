#include "../include/ipc.h"
#include "../include/terminal.h"

typedef struct {
int owner_pid;
int head;
int tail;
int count;
ipc_msg_t queue[IPC_QUEUE_DEPTH];
} ipc_mailbox_t;

static ipc_mailbox_t mailboxes[IPC_MAILBOXES];

static ipc_mailbox_t *find_or_bind_mailbox(int pid, int allow_bind) {
if (pid < 0) return NULL;

for (int i = 0; i < IPC_MAILBOXES; i++) {
    if (mailboxes[i].owner_pid == pid) {
        return &mailboxes[i];
    }
}

if (!allow_bind) return NULL;

for (int i = 0; i < IPC_MAILBOXES; i++) {
    if (mailboxes[i].owner_pid < 0) {
        mailboxes[i].owner_pid = pid;
        mailboxes[i].head = 0;
        mailboxes[i].tail = 0;
        mailboxes[i].count = 0;
        return &mailboxes[i];
    }
}

return NULL;
}

void ipc_init(void) {
for (int i = 0; i < IPC_MAILBOXES; i++) {
    mailboxes[i].owner_pid = -1;
    mailboxes[i].head = 0;
    mailboxes[i].tail = 0;
    mailboxes[i].count = 0;
}
terminal_print("[IPC] Bounded message queue initialized.\n");
}

int ipc_send(int dest_pid, int sender_pid, uint32_t type, const void *buf, size_t len) {
if (dest_pid < 0 || len > IPC_MSG_MAX_BYTES) return -1;
if (len > 0 && !buf) return -1;

ipc_mailbox_t *mbox = find_or_bind_mailbox(dest_pid, 1);
if (!mbox) return -1;
if (mbox->count >= IPC_QUEUE_DEPTH) return -2; /* Queue full */

ipc_msg_t *slot = &mbox->queue[mbox->tail];
slot->sender_pid = sender_pid;
slot->type = type;
slot->len = (uint16_t)len;

const uint8_t *src = (const uint8_t *)buf;
for (size_t i = 0; i < len; i++) {
    slot->data[i] = src[i];
}
for (size_t i = len; i < IPC_MSG_MAX_BYTES; i++) {
    slot->data[i] = 0;
}

mbox->tail = (mbox->tail + 1) % IPC_QUEUE_DEPTH;
mbox->count++;
return 0;
}

int ipc_recv(int target_pid, ipc_msg_t *out_msg) {
if (target_pid < 0 || !out_msg) return -1;

ipc_mailbox_t *mbox = find_or_bind_mailbox(target_pid, 0);
if (!mbox || mbox->count <= 0) return -1;

*out_msg = mbox->queue[mbox->head];
mbox->head = (mbox->head + 1) % IPC_QUEUE_DEPTH;
mbox->count--;
return 0;
}

int ipc_pending(int target_pid) {
if (target_pid < 0) return 0;
ipc_mailbox_t *mbox = find_or_bind_mailbox(target_pid, 0);
return mbox ? mbox->count : 0;
}
