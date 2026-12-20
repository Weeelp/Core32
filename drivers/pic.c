#include "drivers/io.h"
#include "drivers/pic.h"
#include "drivers/driver.h"

void pic_remap(void) {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);

    outb(0x21, 0x20);
    outb(0xA1, 0x28);

    outb(0x21, 0x04);
    outb(0xA1, 0x02);

    outb(0x21, 0x01);
    outb(0xA1, 0x01);
    outb(0x21, 0xFC);
    outb(0xA1, 0xFF);
}

static int pic_start(void) {
    pic_remap();
    return 0;
}

const driver_t pic_driver = {
    "pic", -1, pic_start, 0
};
