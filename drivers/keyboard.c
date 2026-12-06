#include "drivers/io.h"
#include "drivers/keyboard.h"
#include "tty/tty.h"

static unsigned char kbdus[128] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0,
    '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ', 0
};

void keyboard_handler(void) {
    unsigned char scancode = inb(0x60);

    if (scancode < 128) {
        switch (scancode) {
            case 0x1C:
                tty_newline();
                break;
            case 0x0E:
                tty_backspace();
                break;
            case 0x0F:
                tty_tab();
                break;
            case 0x3B:
                tty_switch(0);
                break;
            case 0x3C:
                tty_switch(1);
                break;
            case 0x3D:
                tty_switch(2);
                break;
            default:
                if (kbdus[scancode] != 0) {
                    tty_put_char(kbdus[scancode]);
                }
                break;
        }

        tty_check_space_limit();
        tty_update_cursor();
    }

    outb(0x20, 0x20);
}
