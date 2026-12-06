#ifndef MM_HEAP_H
#define MM_HEAP_H

void  heap_init(void);
void *kmalloc(unsigned int size);
void  kfree(void *ptr);
void *krealloc(void *ptr, unsigned int size);

#endif
