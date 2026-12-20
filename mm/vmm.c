#include "mm/vmm.h"
#include "mm/pmm.h"
#include <stdint.h>

#define SCRATCH_VADDR 0xFFFFF000u
#define SCRATCH_PDE   1023
#define SCRATCH_PTE   1023

extern unsigned int page_directory[1024];

static void scratch_map(unsigned int phys_addr) {
    unsigned int *pt;

    if (!(page_directory[SCRATCH_PDE] & PDE_PRESENT)) return;
    pt = (unsigned int *)(page_directory[SCRATCH_PDE] & ~0xFFFu);
    pt[SCRATCH_PTE] = (phys_addr & ~0xFFFu) | PTE_PRESENT | PTE_WRITABLE;
    __asm__ __volatile__("invlpg %0" : : "m"(*(char *)SCRATCH_VADDR));
}

static void scratch_unmap(void) {
    unsigned int *pt = (unsigned int *)(page_directory[SCRATCH_PDE] & ~0xFFFu);
    if (!pt) return;
    pt[SCRATCH_PTE] = 0;
    __asm__ __volatile__("invlpg %0" : : "m"(*(char *)SCRATCH_VADDR));
}

static unsigned int *get_page_table(unsigned int virt_addr, int create) {
    unsigned int pde_idx = virt_addr >> 22;
    unsigned int *pt;

    if (!(page_directory[pde_idx] & PDE_PRESENT)) {
        unsigned int pt_phys;
        if (!create) return 0;
        pt_phys = pmm_alloc_page();
        if (!pt_phys) return 0;
        scratch_map(pt_phys);
        pt = (unsigned int *)SCRATCH_VADDR;
        for (unsigned int i = 0; i < 1024; i++) pt[i] = 0;
        scratch_unmap();
        page_directory[pde_idx] = pt_phys | PDE_PRESENT | PDE_WRITABLE;
    }
    return (unsigned int *)(page_directory[pde_idx] & ~0xFFFu);
}

void vmm_init(void) {
    unsigned int scratch_pt_phys = 1023 * PAGE_SIZE;
    unsigned int *pt;

    page_directory[SCRATCH_PDE] = scratch_pt_phys | PDE_PRESENT | PDE_WRITABLE;
    scratch_map(scratch_pt_phys);
    pt = (unsigned int *)SCRATCH_VADDR;
    for (unsigned int i = 0; i < 1024; i++) pt[i] = 0;
    scratch_unmap();

    for (unsigned int i = 0; i < 1024; i++)
        vmm_map_page(i * PAGE_SIZE, i * PAGE_SIZE,
                     PTE_PRESENT | PTE_WRITABLE);
}

int vmm_map_page(unsigned int virt_addr, unsigned int phys_addr,
                 unsigned int flags) {
    unsigned int *pt = get_page_table(virt_addr, 1);
    if (!pt) return -1;
    pt[(virt_addr >> 12) & 0x3FF] = (phys_addr & ~0xFFFu) | flags;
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
    unsigned int pte;

    if (!pt) return 0;
    pte = pt[(virt_addr >> 12) & 0x3FF];
    if (!(pte & PTE_PRESENT)) return 0;
    return (pte & ~0xFFFu) | (virt_addr & 0xFFFu);
}

page_entry_info_t getPageAt(void *virt) {
    page_entry_info_t info = {0, 0};
    unsigned int addr = (unsigned int)virt;
    unsigned int *pt = get_page_table(addr, 0);
    unsigned int pte;

    if (!pt) return info;
    pte = pt[(addr >> 12) & 0x3FF];
    info.physicalAddress = pte & ~0xFFFu;
    info.flags = pte & 0xFFFu;
    return info;
}

void updatePageAt(void *virt, page_entry_info_t info) {
    vmm_map_page((unsigned int)virt, info.physicalAddress, info.flags);
}

void *vmm_scratch_map_page(unsigned int phys) {
    scratch_map(phys);
    return (void *)SCRATCH_VADDR;
}

void vmm_scratch_unmap_page(void) {
    scratch_unmap();
}

unsigned int vmm_create_address_space(void) {
    unsigned int pd = pmm_alloc_page();
    unsigned int *p;

    if (!pd) return 0;
    scratch_map(pd);
    p = (unsigned int *)SCRATCH_VADDR;
    for (unsigned int i = 0; i < 1024; i++) p[i] = page_directory[i];
    p[USER_PDE] = 0;
    scratch_unmap();
    return pd;
}

int vmm_map_user_page(unsigned int pd_phys, unsigned int virt,
                      unsigned int phys, unsigned int flags) {
    unsigned int pde_idx = virt >> 22;
    unsigned int pte_idx = (virt >> 12) & 0x3FF;
    unsigned int pt_phys;
    unsigned int *pd;

    if (!pd_phys || virt < USER_BASE || virt >= USER_LIMIT) return -1;
    scratch_map(pd_phys);
    pd = (unsigned int *)SCRATCH_VADDR;
    pt_phys = pd[pde_idx] & ~0xFFFu;
    scratch_unmap();

    if (!pt_phys) {
        pt_phys = pmm_alloc_page();
        if (!pt_phys) return -1;
        scratch_map(pt_phys);
        unsigned int *pt = (unsigned int *)SCRATCH_VADDR;
        for (unsigned int i = 0; i < 1024; i++) pt[i] = 0;
        scratch_unmap();
        scratch_map(pd_phys);
        pd = (unsigned int *)SCRATCH_VADDR;
        pd[pde_idx] = pt_phys | PDE_PRESENT | PDE_WRITABLE | PDE_USER;
        scratch_unmap();
    }

    scratch_map(pt_phys);
    unsigned int *pt = (unsigned int *)SCRATCH_VADDR;
    pt[pte_idx] = (phys & ~0xFFFu) | flags | PTE_USER;
    scratch_unmap();
    return 0;
}

void vmm_destroy_address_space(unsigned int pd_phys) {
    unsigned int pt_phys;
    unsigned int *pd;

    if (!pd_phys) return;
    scratch_map(pd_phys);
    pd = (unsigned int *)SCRATCH_VADDR;
    pt_phys = pd[USER_PDE] & ~0xFFFu;
    pd[USER_PDE] = 0;
    scratch_unmap();

    if (pt_phys) {
        scratch_map(pt_phys);
        unsigned int *pt = (unsigned int *)SCRATCH_VADDR;
        for (unsigned int i = 0; i < 1024; i++)
            if (pt[i] & PTE_PRESENT) pmm_free_page(pt[i] & ~0xFFFu);
        scratch_unmap();
        pmm_free_page(pt_phys);
    }
    pmm_free_page(pd_phys);
}

int vmm_user_range_valid(unsigned int pd_phys, const void *ptr,
                         unsigned int len, int write) {
    unsigned int start = (unsigned int)(uintptr_t)ptr;
    unsigned int end;

    if (!len) return 1;
    if (!pd_phys || start < USER_BASE || start >= USER_LIMIT ||
        len > USER_LIMIT - start) return 0;
    end = start + len;

    for (unsigned int addr = start & ~0xFFFu; addr < end; addr += PAGE_SIZE) {
        unsigned int pde;
        unsigned int pte;
        unsigned int *pd;
        unsigned int *pt;

        scratch_map(pd_phys);
        pd = (unsigned int *)SCRATCH_VADDR;
        pde = pd[addr >> 22];
        scratch_unmap();
        if (!(pde & PDE_PRESENT) || !(pde & PDE_USER)) return 0;

        scratch_map(pde & ~0xFFFu);
        pt = (unsigned int *)SCRATCH_VADDR;
        pte = pt[(addr >> 12) & 0x3FF];
        scratch_unmap();
        if (!(pte & PTE_PRESENT) || !(pte & PTE_USER) ||
            (write && !(pte & PTE_WRITABLE))) return 0;
    }
    return 1;
}
