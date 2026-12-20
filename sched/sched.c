#include "sched/sched.h"
#include "mm/heap.h"
#include "drivers/timer.h"

extern void thread_trampoline(void);
extern void load_cr3(unsigned long pd);
extern void set_tss_esp0(unsigned int esp0);
extern unsigned int page_directory[1024];

thread_t *sched_current_ptr;
static unsigned int loaded_pd = (unsigned int)-1;
static thread_t thread_table[THREAD_MAX];
static unsigned int thread_count;
static unsigned int last_switch_tick;

void sched_init(void) {
    for (unsigned int i = 0; i < THREAD_MAX; i++) {
        thread_table[i].esp = 0;
        thread_table[i].entry = 0;
        thread_table[i].state = THREAD_STOPPED;
        thread_table[i].tty = 0;
        thread_table[i].id = i;
        thread_table[i].next = &thread_table[i];
        thread_table[i].wakeup = 0;
        thread_table[i].page_directory = 0;
        thread_table[i].kstack_top = 0;
        thread_table[i].stdin_fd = -1;
        thread_table[i].stdout_fd = -1;
    }
    thread_table[0].state = THREAD_RUNNABLE;
    thread_count = 1;
    sched_current_ptr = &thread_table[0];
}

static thread_t *alloc_slot(void) {
    for (unsigned int i = 1; i < THREAD_MAX; i++)
        if (&thread_table[i] != sched_current_ptr &&
            thread_table[i].state == THREAD_STOPPED)
            return &thread_table[i];
    if (thread_count < THREAD_MAX) return &thread_table[thread_count++];
    return 0;
}

thread_t *sched_add_context(void (*entry)(void), unsigned int esp,
                            unsigned int pd, unsigned int kstack_top, int tty) {
    thread_t *t = alloc_slot();
    unsigned int count;

    if (!t) return 0;
    t->esp = esp;
    t->entry = entry;
    t->state = THREAD_RUNNABLE;
    t->tty = tty;
    t->page_directory = pd;
    t->kstack_top = kstack_top;
    t->stdin_fd = -1;
    t->stdout_fd = -1;
    t->wakeup = 0;

    count = (unsigned int)(t - thread_table) + 1;
    if (count > thread_count) thread_count = count;
    for (unsigned int i = 0; i < thread_count; i++)
        thread_table[i].next = &thread_table[(i + 1) % thread_count];
    return t;
}

thread_t *sched_create_thread(void (*entry)(void), int tty) {
    unsigned int stack;
    unsigned int top;
    unsigned int *frame;
    thread_t *thread;

    if (!entry) return 0;
    stack = (unsigned int)kmalloc(THREAD_STACK_SIZE);
    if (!stack) return 0;
    top = (stack + THREAD_STACK_SIZE) & ~0xFu;
    frame = (unsigned int *)top - 12;
    for (unsigned int i = 0; i < 8; i++) frame[i] = 0;
    frame[8] = 0x20;
    frame[9] = (unsigned int)thread_trampoline;
    frame[10] = 0x08;
    frame[11] = 0x202;
    thread = sched_add_context(entry, (unsigned int)frame, 0, 0, tty);
    if (!thread) kfree((void *)stack);
    return thread;
}

void schedule(void) {
    thread_t *next;
    unsigned int now = timer_get_ticks();

    for (unsigned int i = 0; i < thread_count; i++)
        if (thread_table[i].state == THREAD_SLEEPING &&
            (int)(now - thread_table[i].wakeup) >= 0)
            thread_table[i].state = THREAD_RUNNABLE;

    if (now - last_switch_tick < SCHED_SWITCH_TICKS) return;
    last_switch_tick = now;
    next = sched_current_ptr->next;
    while (next != sched_current_ptr && next->state != THREAD_RUNNABLE)
        next = next->next;
    if (next == sched_current_ptr) return;

    sched_current_ptr = next;
    if (next->page_directory != loaded_pd) {
        load_cr3(next->page_directory ? next->page_directory
                                      : (unsigned long)page_directory);
        loaded_pd = next->page_directory;
    }
    if (next->page_directory) set_tss_esp0(next->kstack_top);
}

thread_t *sched_current(void) {
    return sched_current_ptr;
}

void sched_exit(void) {
    sched_current_ptr->state = THREAD_STOPPED;
    for (;;) __asm__ __volatile__("hlt");
}

void sched_sleep(unsigned int ticks) {
    thread_t *self = sched_current_ptr;
    self->wakeup = timer_get_ticks() + ticks;
    self->state = THREAD_SLEEPING;
    while (self->state != THREAD_RUNNABLE)
        __asm__ __volatile__("sti; hlt");
}
