#ifndef MM_HEAP_H
#define MM_HEAP_H

int   heap_init(void);
void *kmalloc(unsigned int size);
void  kfree(void *ptr);

#endif
