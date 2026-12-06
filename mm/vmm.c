#include "mm/vmm.h"
#include "mm/pmm.h"

#define SCRATCH_VADDR 0xFFFFF000
#define SCRATCH_PDE   1023
#define SCRATCH_PTE   1023

extern unsigned int page_directory[1024];

static void scratch_map(unsigned int phys_addr) {
    if (!(page_directory[SCRATCH_PDE] & PDE_PRESENT)) return;
    unsigned int *pt = (unsigned int *)(page_directory[SCRATCH_PDE] & ~0xFFF);
    pt[SCRATCH_PTE] = (phys_addr & ~0xFFF) | PTE_PRESENT | PTE_WRITABLE;
    __asm__ __volatile__("invlpg %0" : : "m"(*(char *)SCRATCH_VADDR));
}

static void scratch_unmap(void) {
    unsigned int *pt = (unsigned int *)(page_directory[SCRATCH_PDE] & ~0xFFF);
    if (pt) {
        pt[SCRATCH_PTE] = 0;
        __asm__ __volatile__("invlpg %0" : : "m"(*(char *)SCRATCH_VADDR));
    }
}

static unsigned int *get_page_table(unsigned int virt_addr, int create) {
    unsigned int pde_idx = virt_addr >> 22;
    if (!(page_directory[pde_idx] & PDE_PRESENT)) {
        if (!create) return 0;
        unsigned int pt_phys = pmm_alloc_page();
        if (!pt_phys) return 0;
        scratch_map(pt_phys);
        unsigned int *pt = (unsigned int *)SCRATCH_VADDR;
        for (int i = 0; i < 1024; i++) pt[i] = 0;
        scratch_unmap();
        page_directory[pde_idx] = pt_phys | PDE_PRESENT | PDE_WRITABLE;
    }
    return (unsigned int *)(page_directory[pde_idx] & ~0xFFF);
}

void vmm_init(void) {
    unsigned int scratch_pt_phys = 1023 * PAGE_SIZE;
    for (int i = 0; i < 1024; i++) ((unsigned int *)scratch_pt_phys)[i] = 0;
    page_directory[SCRATCH_PDE] = scratch_pt_phys | PDE_PRESENT | PDE_WRITABLE;

    for (unsigned int i = 0; i < 1024; i++)
        vmm_map_page(i * PAGE_SIZE, i * PAGE_SIZE, PTE_PRESENT | PTE_WRITABLE);
}

int vmm_map_page(unsigned int virt_addr, unsigned int phys_addr, unsigned int flags) {
    unsigned int *pt = get_page_table(virt_addr, 1);
    if (!pt) return -1;
    pt[(virt_addr >> 12) & 0x3FF] = (phys_addr & ~0xFFF) | flags;
    __asm__ __volatile__("invlpg %0" : : "m"(*(char *)virt_addr));
    return 0;
}

void vmm_unmap_page(unsigned int virt_addr) {
    unsigned int *pt = get_page_table(virt_addr, 0);
    if (!pt) return;
    pt[(virt_addr >> 12) & 0x3FF] = 0;
    __asm__ __volatile__("invlpg %0" : : "m"(*(char *)virt_addr));
}

unsigned int vmm_get_physical(unsigned int virt_addr) {
    unsigned int *pt = get_page_table(virt_addr, 0);
    if (!pt) return 0;
    unsigned int pte = pt[(virt_addr >> 12) & 0x3FF];
    if (!(pte & PTE_PRESENT)) return 0;
    return (pte & ~0xFFF) | (virt_addr & 0xFFF);
}
