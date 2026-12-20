#ifndef SCHED_SCHED_H
#define SCHED_SCHED_H

#define THREAD_MAX          8
#define THREAD_STACK_SIZE   4096
#define THREAD_RUNNABLE     1
#define THREAD_STOPPED      0
#define THREAD_SLEEPING     2
#define SCHED_SWITCH_TICKS  10

typedef struct thread {
    unsigned int esp;
    void (*entry)(void);
    int state;
    int tty;
    unsigned int id;
    struct thread *next;
    unsigned int wakeup;
    unsigned int page_directory;
    unsigned int kstack_top;
    int stdin_fd;
    int stdout_fd;
} thread_t;

void      sched_init(void);
thread_t *sched_create_thread(void (*entry)(void), int tty);
thread_t *sched_add_context(void (*entry)(void), unsigned int esp,
                            unsigned int pd, unsigned int kstack_top, int tty);
void      schedule(void);
thread_t *sched_current(void);
extern thread_t *sched_current_ptr;
void      sched_exit(void);
void      sched_sleep(unsigned int ticks);

extern void (*irq_stub_pointers[16])(void);

#endif
