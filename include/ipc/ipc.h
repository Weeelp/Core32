#ifndef IPC_IPC_H
#define IPC_IPC_H

#define IPC_MAX_MESSAGES 8
#define IPC_MESSAGE_SIZE 64

void ipc_init(void);
int  ipc_send(unsigned int from, unsigned int to,
             const void *data, unsigned int len);
int  ipc_recv(unsigned int to, void *data, unsigned int len,
             unsigned int *from);

#endif
