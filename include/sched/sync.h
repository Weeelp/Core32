#ifndef SCHED_SYNC_H
#define SCHED_SYNC_H

typedef volatile unsigned int spinlock_t;

static inline void spin_init(spinlock_t *l) { *l = 0; }

static inline void spin_lock(spinlock_t *l) {
    while (__sync_lock_test_and_set(l, 1)) {
        while (*l) __asm__ __volatile__("pause");
    }
}

static inline void spin_unlock(spinlock_t *l) {
    __sync_lock_release(l);
}

static inline unsigned int spin_lock_irqsave(spinlock_t *l) {
    unsigned int flags;
    __asm__ __volatile__("pushfl; pop %0; cli" : "=r"(flags) :: "memory");
    spin_lock(l);
    return flags;
}

static inline void spin_unlock_irqrestore(spinlock_t *l, unsigned int flags) {
    spin_unlock(l);
    if (flags & (1u << 9))
        __asm__ __volatile__("sti" ::: "memory");
}

#endif
