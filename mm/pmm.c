#include "mm/pmm.h"
#include <stdint.h>

static unsigned char pmm_bitmap[MAX_PHYS_PAGES / 8];
static unsigned int pmm_total_pages;
static unsigned int pmm_free_pages;

extern unsigned char _kernel_end[];

static void pmm_set_used(unsigned int page) {
    unsigned char mask;

    if (page >= MAX_PHYS_PAGES) return;
    mask = (unsigned char)(1u << (page % 8));
    if (!(pmm_bitmap[page / 8] & mask)) {
        pmm_bitmap[page / 8] |= mask;
        pmm_free_pages--;
    }
}

static void reserve_range(uint64_t base, uint64_t length) {
    uint64_t limit = (uint64_t)MAX_PHYS_PAGES * PAGE_SIZE;
    uint64_t end = base + length;
    unsigned int first;
    unsigned int last;

    if (!length || base >= limit) return;
    if (end > limit || end < base) end = limit;
    first = (unsigned int)(base / PAGE_SIZE);
    last = (unsigned int)((end + PAGE_SIZE - 1) / PAGE_SIZE);
    for (unsigned int page = first; page < last; page++)
        pmm_set_used(page);
}

static void reserve_boot_data(multiboot_info_t *mbi) {
    multiboot_module_t *mods;

    reserve_range((uintptr_t)mbi, sizeof(*mbi));
    if (mbi->flags & (1u << 6))
        reserve_range(mbi->mmap_addr, mbi->mmap_length);
    if (!(mbi->flags & (1u << 3))) return;

    reserve_range(mbi->mods_addr,
                  (uint64_t)mbi->mods_count * sizeof(multiboot_module_t));
    mods = (multiboot_module_t *)(uintptr_t)mbi->mods_addr;
    for (unsigned int i = 0; i < mbi->mods_count; i++) {
        reserve_range(mods[i].mod_start,
                      (uint64_t)mods[i].mod_end - mods[i].mod_start);
        reserve_range(mods[i].string, PAGE_SIZE);
    }
}

int pmm_init(multiboot_info_t *mbi) {
    multiboot_mmap_entry_t *map;
    unsigned int end;

    for (unsigned int i = 0; i < MAX_PHYS_PAGES / 8; i++)
        pmm_bitmap[i] = 0xFF;
    pmm_total_pages = 0;
    pmm_free_pages = 0;

    if (!mbi || !(mbi->flags & (1u << 6))) return -1;

    map = (multiboot_mmap_entry_t *)(uintptr_t)mbi->mmap_addr;
    end = mbi->mmap_addr + mbi->mmap_length;
    while ((unsigned int)(uintptr_t)map < end) {
        uint64_t base;
        uint64_t length;
        unsigned int first;
        unsigned int last;

        if (map->type == 1) {
            uint64_t limit = (uint64_t)MAX_PHYS_PAGES * PAGE_SIZE;
            uint64_t end;

            base = ((uint64_t)map->base_addr_high << 32) | map->base_addr_low;
            length = ((uint64_t)map->length_high << 32) | map->length_low;
            end = base + length;
            if (base < limit && length && end > base) {
                if (end > limit) end = limit;
                first = (unsigned int)((base + PAGE_SIZE - 1) / PAGE_SIZE);
                last = (unsigned int)(end / PAGE_SIZE);
                for (unsigned int page = first; page < last; page++) {
                    unsigned char mask = (unsigned char)(1u << (page % 8));
                    if (pmm_bitmap[page / 8] & mask) {
                        pmm_bitmap[page / 8] &= (unsigned char)~mask;
                        pmm_total_pages++;
                        pmm_free_pages++;
                    }
                }
            }
        }
        if (map->size < 20) break;
        map = (multiboot_mmap_entry_t *)((unsigned int)(uintptr_t)map +
                                         map->size + 4);
    }

    reserve_range(0, (uintptr_t)_kernel_end);
    reserve_boot_data(mbi);
    pmm_set_used(1023);
    return pmm_total_pages != 0 ? 0 : -1;
}

unsigned int pmm_alloc_page(void) {
    for (unsigned int i = 0; i < MAX_PHYS_PAGES; i++) {
        unsigned char mask = (unsigned char)(1u << (i % 8));
        if (!(pmm_bitmap[i / 8] & mask)) {
            pmm_bitmap[i / 8] |= mask;
            pmm_free_pages--;
            return i * PAGE_SIZE;
        }
    }
    return 0;
}

void pmm_free_page(unsigned int phys_addr) {
    unsigned int page = phys_addr / PAGE_SIZE;
    unsigned char mask;

    if (page >= MAX_PHYS_PAGES) return;
    mask = (unsigned char)(1u << (page % 8));
    if (pmm_bitmap[page / 8] & mask) {
        pmm_bitmap[page / 8] &= (unsigned char)~mask;
        pmm_free_pages++;
    }
}

unsigned int pmm_get_free_pages(void)  { return pmm_free_pages; }
unsigned int pmm_get_total_pages(void) { return pmm_total_pages; }
unsigned int allocPage(void)           { return pmm_alloc_page(); }
