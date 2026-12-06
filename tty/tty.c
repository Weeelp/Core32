#include "drivers/io.h"
#include "tty/tty.h"

struct tty {
    char buffer[TTY_BUFFER_SIZE];
    int video_index;
};

static struct tty terminals[TTY_COUNT];
static int current_tty;
static int video_index;

void tty_update_cursor(void) {
    unsigned short position = video_index / 2;

    outb(0x3D4, 0x0F);
    outb(0x3D5, (unsigned char)(position & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (unsigned char)((position >> 8) & 0xFF));
}

void tty_switch(unsigned int tty) {
    if (tty >= TTY_COUNT || tty == (unsigned int)current_tty) {
        return;
    }

    char *video_memory = (char *)0xB8000;

    for (int i = 0; i < TTY_BUFFER_SIZE; i++) {
        terminals[current_tty].buffer[i] = video_memory[i];
    }
    terminals[current_tty].video_index = video_index;

    current_tty = tty;

    for (int i = 0; i < TTY_BUFFER_SIZE; i++) {
        video_memory[i] = terminals[current_tty].buffer[i];
    }
    video_index = terminals[current_tty].video_index;

    tty_update_cursor();
}

void tty_init(void) {
    for (int t = 0; t < TTY_COUNT; t++) {
        for (int i = 0; i < TTY_BUFFER_SIZE; i += 2) {
            terminals[t].buffer[i] = ' ';
            terminals[t].buffer[i + 1] = 0x07;
        }
        terminals[t].video_index = 0;
    }

    terminals[0].video_index = 4;
    current_tty = 0;
    video_index = 0;
}

void tty_put_char(char c) {
    char *video_memory = (char *)0xB8000;
    video_memory[video_index] = c;
    video_memory[video_index + 1] = 0x0E;
    video_index += 2;
}

void tty_newline(void) {
    video_index = ((video_index / 160) + 1) * 160;
}

void tty_backspace(void) {
    if (video_index > 0) {
        video_index -= 2;
        char *video_memory = (char *)0xB8000;
        video_memory[video_index] = ' ';
        video_memory[video_index + 1] = 0x07;
    }
}

void tty_tab(void) {
    for (int i = 0; i < 4; i++) {
        tty_put_char(' ');
    }
}

void tty_check_space_limit(void) {
    if (video_index < TTY_BUFFER_SIZE) {
        return;
    }

    char *video_memory = (char *)0xB8000;

    for (int i = 0; i < 3840; i++) {
        video_memory[i] = video_memory[i + 160];
    }

    for (int i = 3840; i < TTY_BUFFER_SIZE; i += 2) {
        video_memory[i] = ' ';
        video_memory[i + 1] = 0x07;
    }

    video_index = 3840;
}

void tty_clear_screen(void) {
    char *video_memory = (char *)0xB8000;

    for (int i = 0; i < TTY_BUFFER_SIZE; i += 2) {
        video_memory[i] = ' ';
        video_memory[i + 1] = 0x07;
    }

    video_index = 0;
}

void tty_puts(const char *str) {
  while (*str) tty_put_char(*str++);
}
