#include "ipc/ipc.h"

struct ipc_message {
    unsigned int from;
    unsigned int to;
    unsigned int len;
    unsigned char data[IPC_MESSAGE_SIZE];
    unsigned char used;
};

static struct ipc_message messages[IPC_MAX_MESSAGES];

void ipc_init(void) {
    for (unsigned int i = 0; i < IPC_MAX_MESSAGES; i++)
        messages[i].used = 0;
}

int ipc_send(unsigned int from, unsigned int to,
             const void *data, unsigned int len) {
    if (!data || !len || len > IPC_MESSAGE_SIZE) return -1;

    for (unsigned int i = 0; i < IPC_MAX_MESSAGES; i++) {
        if (messages[i].used) continue;

        messages[i].from = from;
        messages[i].to = to;
        messages[i].len = len;
        for (unsigned int j = 0; j < len; j++)
            messages[i].data[j] = ((const unsigned char *)data)[j];
        messages[i].used = 1;
        return (int)len;
    }
    return -1;
}

int ipc_recv(unsigned int to, void *data, unsigned int len,
             unsigned int *from) {
    if (!data || !len) return -1;

    for (unsigned int i = 0; i < IPC_MAX_MESSAGES; i++) {
        struct ipc_message *message = &messages[i];
        if (!message->used || message->to != to) continue;
        if (len < message->len) return -1;

        for (unsigned int j = 0; j < message->len; j++)
            ((unsigned char *)data)[j] = message->data[j];
        if (from) *from = message->from;
        len = message->len;
        message->used = 0;
        return (int)len;
    }
    return 0;
}
