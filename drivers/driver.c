#include "drivers/driver.h"
#include "drivers/idt.h"

extern void (*irq_stub_pointers[16])(void);

static const driver_t *drivers[DRIVER_MAX];
static unsigned int driver_count;
static unsigned char driver_started[DRIVER_MAX];

static int same_name(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

int driver_register(const driver_t *driver) {
    if (!driver || !driver->name || driver_count >= DRIVER_MAX)
        return -1;

    for (unsigned int i = 0; i < driver_count; i++)
        if (same_name(drivers[i]->name, driver->name)) return -1;

    drivers[driver_count] = driver;
    driver_started[driver_count] = 0;
    driver_count++;
    return 0;
}

int driver_init_all(void) {
    for (unsigned int i = 0; i < driver_count; i++) {
        const driver_t *driver = drivers[i];

        if (driver_started[i]) continue;
        if (driver->init && driver->init() != 0) return -1;

        if (driver->handler) {
            if (driver->irq < 0 || driver->irq >= 16) return -1;
            set_interrupt_handler((unsigned char)(0x20 + driver->irq),
                                  irq_stub_pointers[driver->irq], 0x08, 0x8E);
            register_interrupt_handler((unsigned char)(0x20 + driver->irq),
                                       driver->handler);
        }
        driver_started[i] = 1;
    }
    return 0;
}
