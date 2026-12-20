#include "drivers/io.h"
#include "drivers/timer.h"
#include "drivers/driver.h"

static unsigned int timer_ticks;

static int timer_start(void) {
    timer_init(100);
    return 0;
}

void timer_init(unsigned int hz) {
    unsigned int divisor = 1193182 / hz;
    outb(0x43, 0x36);
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
}

void timer_callback(void) {
    timer_ticks++;
}

unsigned int timer_get_ticks(void) {
    return timer_ticks;
}

const driver_t timer_driver = {
    "pit", 0, timer_start, timer_callback
};
