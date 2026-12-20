#ifndef DRIVERS_DRIVER_H
#define DRIVERS_DRIVER_H

#define DRIVER_MAX 8

struct driver {
    const char *name;
    int irq;
    int  (*init)(void);
    void (*handler)(void);
};

typedef struct driver driver_t;

int              driver_register(const driver_t *driver);

int              driver_init_all(void);

#endif
