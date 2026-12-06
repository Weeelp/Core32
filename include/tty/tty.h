#ifndef TTY_TTY_H
#define TTY_TTY_H

#define TTY_COUNT 3
#define TTY_BUFFER_SIZE 4000

void tty_init(void);
void tty_switch(unsigned int tty);
void tty_update_cursor(void);
void tty_clear_screen(void);
void tty_check_space_limit(void);
void tty_put_char(char c);
void tty_newline(void);
void tty_backspace(void);
void tty_tab(void);
void tty_puts(const char *str);

#endif
