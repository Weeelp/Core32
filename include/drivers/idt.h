#ifndef DRIVERS_IDT_H
#define DRIVERS_IDT_H

void set_interrupt_handler(unsigned char num, void (*base)(), unsigned short selector, unsigned char flags);
void register_interrupt_handler(unsigned char num, void (*handler)(void));
void *get_interrupt_handler(unsigned char num);
void irq_handler_c(unsigned int vector);

#endif
