#include "mm/heap.h"
#include "mm/pmm.h"
#include "mm/vmm.h"

#define HEAP_START        0x400000
#define HEAP_INITIAL_SIZE 0x100000

typedef struct heap_block {
    unsigned int        size;
    unsigned char       used;
    struct heap_block  *next;
    struct heap_block  *prev;
} heap_block_t;

static heap_block_t *heap_first = 0;

void heap_init(void) {
    for (unsigned int i = 0; i < HEAP_INITIAL_SIZE / PAGE_SIZE; i++) {
        unsigned int phys = pmm_alloc_page();
        if (!phys) break;
        vmm_map_page(HEAP_START + i * PAGE_SIZE, phys, PTE_PRESENT | PTE_WRITABLE);
    }
    heap_first        = (heap_block_t *)HEAP_START;
    heap_first->size  = HEAP_INITIAL_SIZE - sizeof(heap_block_t);
    heap_first->used  = 0;
    heap_first->next  = 0;
    heap_first->prev  = 0;
}

void *kmalloc(unsigned int size) {
    if (!size) return 0;
    size = (size + 3) & ~3u;
    for (heap_block_t *b = heap_first; b; b = b->next) {
        if (b->used || b->size < size) continue;
        unsigned int rem = b->size - size;
        if (rem > sizeof(heap_block_t) + 4) {
            heap_block_t *nb = (heap_block_t *)((unsigned char *)b + sizeof(heap_block_t) + size);
            nb->size = rem - sizeof(heap_block_t);
            nb->used = 0;
            nb->next = b->next;
            nb->prev = b;
            if (b->next) b->next->prev = nb;
            b->next = nb;
            b->size = size;
        }
        b->used = 1;
        return (unsigned char *)b + sizeof(heap_block_t);
    }
    return 0;
}

void kfree(void *ptr) {
    if (!ptr) return;
    heap_block_t *b = (heap_block_t *)((unsigned char *)ptr - sizeof(heap_block_t));
    if (!b->used) return;
    b->used = 0;
    if (b->next && !b->next->used) {
        b->size += sizeof(heap_block_t) + b->next->size;
        b->next  = b->next->next;
        if (b->next) b->next->prev = b;
    }
    if (b->prev && !b->prev->used) {
        b->prev->size += sizeof(heap_block_t) + b->size;
        b->prev->next  = b->next;
        if (b->next) b->next->prev = b->prev;
    }
}

void *krealloc(void *ptr, unsigned int size) {
    if (!ptr) return kmalloc(size);
    if (!size) { kfree(ptr); return 0; }
    heap_block_t *b = (heap_block_t *)((unsigned char *)ptr - sizeof(heap_block_t));
    if (b->size >= size) return ptr;
    void *np = kmalloc(size);
    if (np) {
        unsigned int n = b->size < size ? b->size : size;
        for (unsigned int i = 0; i < n; i++)
            ((char *)np)[i] = ((char *)ptr)[i];
        kfree(ptr);
    }
    return np;
}
