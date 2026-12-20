#ifndef TTY_TTY_H
#define TTY_TTY_H

#define TTY_COUNT 4
#define TTY_BUFFER_SIZE 4000
#define TTY_INPUT_SIZE  128

void tty_init(void);
void tty_switch(unsigned int tty);
void tty_update_cursor(void);
void tty_clear_screen(void);
void tty_clear_to(unsigned int tty);
void tty_check_space_limit(void);
void tty_put_char(char c);
void tty_put_char_to(unsigned int tty, char c);
void tty_newline(void);
void tty_newline_to(unsigned int tty);
void tty_backspace(void);
void tty_tab(void);
void tty_puts(const char *str);
void tty_puts_to(unsigned int tty, const char *str);
void tty_input_char(char c);
void tty_input_backspace(void);
int  tty_read_to(unsigned int tty, void *buf, unsigned int len);

#endif
