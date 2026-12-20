#include "drivers/io.h"
#include "sched/sync.h"
#include "tty/tty.h"

struct tty {
    char buffer[TTY_BUFFER_SIZE];
    int video_index;
    char color;
    char input[TTY_INPUT_SIZE];
    unsigned int input_head;
    unsigned int input_tail;
    unsigned int input_count;
};

static struct tty terminals[TTY_COUNT];
static int current_tty;
static char *const video_memory = (char *)0xB8000;
static spinlock_t tty_lock;

static struct tty *cur(void) {
    return &terminals[current_tty];
}

static void sync_cell(struct tty *t, int index) {
    if (t != cur()) return;
    video_memory[index]     = t->buffer[index];
    video_memory[index + 1] = t->buffer[index + 1];
}

static void sync_all(struct tty *t) {
    if (t != cur()) return;
    for (int i = 0; i < TTY_BUFFER_SIZE; i++)
        video_memory[i] = t->buffer[i];
}

static void scroll(struct tty *t) {
    for (int i = 0; i < TTY_BUFFER_SIZE - 160; i++)
        t->buffer[i] = t->buffer[i + 160];

    for (int i = TTY_BUFFER_SIZE - 160; i < TTY_BUFFER_SIZE; i += 2) {
        t->buffer[i]     = ' ';
        t->buffer[i + 1] = t->color;
    }

    t->video_index = TTY_BUFFER_SIZE - 160;
    sync_all(t);
}

static void update_cursor_locked(void) {
    unsigned short position = terminals[current_tty].video_index / 2;

    outb(0x3D4, 0x0F);
    outb(0x3D5, (unsigned char)(position & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (unsigned char)((position >> 8) & 0xFF));
}

static void put_char_at(struct tty *t, char c) {
    if (t->video_index >= TTY_BUFFER_SIZE)
        scroll(t);

    t->buffer[t->video_index]     = c;
    t->buffer[t->video_index + 1] = t->color;
    sync_cell(t, t->video_index);
    t->video_index += 2;
}

void tty_update_cursor(void) {
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    update_cursor_locked();
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_switch(unsigned int tty) {
    if (tty >= TTY_COUNT || tty == (unsigned int)current_tty) {
        return;
    }

    unsigned int flags = spin_lock_irqsave(&tty_lock);
    current_tty = tty;
    sync_all(cur());
    spin_unlock_irqrestore(&tty_lock, flags);

    tty_update_cursor();
}

void tty_init(void) {
    static const char colors[TTY_COUNT] = {0x0E, 0x0A, 0x0B, 0x0C};

    spin_init(&tty_lock);

    for (int t = 0; t < TTY_COUNT; t++) {
        for (int i = 0; i < TTY_BUFFER_SIZE; i += 2) {
            terminals[t].buffer[i]     = ' ';
            terminals[t].buffer[i + 1] = colors[t];
        }
        terminals[t].video_index = 0;
        terminals[t].color       = colors[t];
        terminals[t].input_head  = 0;
        terminals[t].input_tail  = 0;
        terminals[t].input_count = 0;
    }

    current_tty = 0;
    sync_all(cur());
}

void tty_put_char(char c) {
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    put_char_at(cur(), c);
    update_cursor_locked();
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_put_char_to(unsigned int tty, char c) {
    if (tty >= TTY_COUNT) return;
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    put_char_at(&terminals[tty], c);
    if (tty == (unsigned int)current_tty) update_cursor_locked();
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_newline(void) {
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    struct tty *t = cur();
    t->video_index = ((t->video_index / 160) + 1) * 160;
    update_cursor_locked();
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_newline_to(unsigned int tty) {
    if (tty >= TTY_COUNT) return;
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    struct tty *t = &terminals[tty];
    t->video_index = ((t->video_index / 160) + 1) * 160;
    if (tty == (unsigned int)current_tty) update_cursor_locked();
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_backspace(void) {
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    struct tty *t = cur();
    if (t->video_index > 0) {
        t->video_index -= 2;
        t->buffer[t->video_index]     = ' ';
        t->buffer[t->video_index + 1] = t->color;
        sync_cell(t, t->video_index);
    }
    update_cursor_locked();
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_tab(void) {
    for (int i = 0; i < 4; i++) {
        tty_put_char(' ');
    }
}

void tty_check_space_limit(void) {
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    if (cur()->video_index >= TTY_BUFFER_SIZE) {
        scroll(cur());
    }
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_clear_screen(void) {
    tty_clear_to((unsigned int)current_tty);
}

void tty_clear_to(unsigned int tty) {
    unsigned int flags;
    struct tty *t;

    if (tty >= TTY_COUNT) return;
    flags = spin_lock_irqsave(&tty_lock);
    t = &terminals[tty];

    for (int i = 0; i < TTY_BUFFER_SIZE; i += 2) {
        t->buffer[i]     = ' ';
        t->buffer[i + 1] = t->color;
    }

    t->video_index = 0;
    sync_all(t);
    if (tty == (unsigned int)current_tty) update_cursor_locked();
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_puts(const char *str) {
    while (*str) tty_put_char(*str++);
}

void tty_puts_to(unsigned int tty, const char *str) {
    while (*str) tty_put_char_to(tty, *str++);
}

void tty_input_char(char c) {
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    struct tty *t = cur();

    if (t->input_count < TTY_INPUT_SIZE) {
        t->input[t->input_tail] = c;
        t->input_tail = (t->input_tail + 1) % TTY_INPUT_SIZE;
        t->input_count++;
    }
    spin_unlock_irqrestore(&tty_lock, flags);
}

void tty_input_backspace(void) {
    unsigned int flags = spin_lock_irqsave(&tty_lock);
    struct tty *t = cur();

    if (t->input_count && t->input[t->input_tail ? t->input_tail - 1 : TTY_INPUT_SIZE - 1] != '\n') {
        t->input_tail = t->input_tail ? t->input_tail - 1 : TTY_INPUT_SIZE - 1;
        t->input_count--;
    }
    spin_unlock_irqrestore(&tty_lock, flags);
}

int tty_read_to(unsigned int tty, void *buf, unsigned int len) {
    unsigned char *dst = (unsigned char *)buf;
    unsigned int flags;
    unsigned int count = 0;

    if (tty >= TTY_COUNT || !buf || !len) return -1;
    flags = spin_lock_irqsave(&tty_lock);
    while (count < len && terminals[tty].input_count) {
        dst[count++] = terminals[tty].input[terminals[tty].input_head];
        terminals[tty].input_head = (terminals[tty].input_head + 1) % TTY_INPUT_SIZE;
        terminals[tty].input_count--;
    }
    spin_unlock_irqrestore(&tty_lock, flags);
    return (int)count;
}
