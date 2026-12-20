#include "drivers/io.h"
#include "drivers/keyboard.h"
#include "drivers/driver.h"
#include "tty/tty.h"

static unsigned char kbdus[128] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0,
    '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ', 0
};

const driver_t keyboard_driver = {
    "keyboard", 1, 0, keyboard_handler
};

void keyboard_handler(void) {
    unsigned char scancode = inb(0x60);

    if (scancode < 128) {
        switch (scancode) {
            case 0x1C:
                tty_newline();
                tty_input_char('\n');
                break;
            case 0x0E:
                tty_backspace();
                tty_input_backspace();
                break;
            case 0x0F:
                tty_tab();
                tty_input_char('\t');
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
            case 0x3E:
                tty_switch(3);
                break;
            case 0x58:
                __asm__ __volatile__("int $0x03");
                break;
            default:
                if (kbdus[scancode] != 0) {
                    tty_put_char(kbdus[scancode]);
                    tty_input_char(kbdus[scancode]);
                }
                break;
        }

        tty_check_space_limit();
        tty_update_cursor();
    }
}
