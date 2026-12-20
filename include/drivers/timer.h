#ifndef DRIVERS_TIMER_H
#define DRIVERS_TIMER_H

void timer_init(unsigned int hz);
void timer_callback(void);

struct driver;
extern const struct driver timer_driver;
unsigned int timer_get_ticks(void);

#endif
