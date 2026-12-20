#ifndef DRIVERS_KEYBOARD_H
#define DRIVERS_KEYBOARD_H

void keyboard_handler(void);

struct driver;
extern const struct driver keyboard_driver;

#endif
