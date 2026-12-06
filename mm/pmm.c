#include "mm/pmm.h"

static unsigned char pmm_bitmap[MAX_PHYS_PAGES / 8];
static unsigned int  pmm_total_pages = 0;
static unsigned int  pmm_free_pages  = 0;

static void pmm_set_used(unsigned int page) {
    if (page < MAX_PHYS_PAGES && !(pmm_bitmap[page / 8] & (1 << (page % 8)))) {
        pmm_bitmap[page / 8] |= (1 << (page % 8));
        pmm_free_pages--;
    }
}

void pmm_init(multiboot_info_t *mbi) {
    for (int i = 0; i < MAX_PHYS_PAGES / 8; i++)
        pmm_bitmap[i] = 0xFF;

    if (!(mbi->flags & (1 << 6)))
        return;

    multiboot_mmap_entry_t *mmap = (multiboot_mmap_entry_t *)mbi->mmap_addr;
    unsigned int mmap_end = (unsigned long)mmap + mbi->mmap_length;

    while ((unsigned long)mmap < mmap_end) {
        if (mmap->type == 1) {
            unsigned int start_page = (mmap->base_addr_low + PAGE_SIZE - 1) / PAGE_SIZE;
            unsigned int end_page   = (mmap->base_addr_low + mmap->length_low) / PAGE_SIZE;
            if (end_page > MAX_PHYS_PAGES) end_page = MAX_PHYS_PAGES;
            for (unsigned int p = start_page; p < end_page; p++) {
                pmm_bitmap[p / 8] &= ~(1 << (p % 8));
                pmm_free_pages++;
                pmm_total_pages++;
            }
        }
        mmap = (multiboot_mmap_entry_t *)((unsigned long)mmap + mmap->size + 4);
    }

    pmm_set_used(0);
    for (unsigned int p = 256; p < 300; p++) pmm_set_used(p);
    pmm_set_used(1023);
}

unsigned int pmm_alloc_page(void) {
    for (unsigned int i = 0; i < MAX_PHYS_PAGES; i++) {
        if (!(pmm_bitmap[i / 8] & (1 << (i % 8)))) {
            pmm_bitmap[i / 8] |= (1 << (i % 8));
            pmm_free_pages--;
            return i * PAGE_SIZE;
        }
    }
    return 0;
}

void pmm_free_page(unsigned int phys_addr) {
    unsigned int page = phys_addr / PAGE_SIZE;
    if (page < MAX_PHYS_PAGES && (pmm_bitmap[page / 8] & (1 << (page % 8)))) {
        pmm_bitmap[page / 8] &= ~(1 << (page % 8));
        pmm_free_pages++;
    }
}

unsigned int pmm_get_free_pages(void)  { return pmm_free_pages; }
unsigned int pmm_get_total_pages(void) { return pmm_total_pages; }
