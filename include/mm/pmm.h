#ifndef MM_PMM_H
#define MM_PMM_H

#include "multiboot.h"

#define PAGE_SIZE       4096
#define MAX_PHYS_PAGES  32768

int          pmm_init(multiboot_info_t *mbi);
unsigned int pmm_alloc_page(void);
void         pmm_free_page(unsigned int phys_addr);
unsigned int pmm_get_free_pages(void);
unsigned int pmm_get_total_pages(void);
unsigned int allocPage(void);

#endif
