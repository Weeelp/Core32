#ifndef MM_VMM_H
#define MM_VMM_H

#define PDE_PRESENT   (1u << 0)
#define PDE_WRITABLE  (1u << 1)
#define PDE_USER      (1u << 2)
#define PDE_PWT       (1u << 3)
#define PDE_PCD       (1u << 4)
#define PDE_ACCESSED  (1u << 5)
#define PDE_DIRTY     (1u << 6)
#define PDE_PS        (1u << 7)

#define PTE_PRESENT   (1u << 0)
#define PTE_WRITABLE  (1u << 1)
#define PTE_USER      (1u << 2)
#define PTE_PWT       (1u << 3)
#define PTE_PCD       (1u << 4)
#define PTE_ACCESSED  (1u << 5)
#define PTE_DIRTY     (1u << 6)
#define PTE_PAT       (1u << 7)
#define PTE_GLOBAL    (1u << 8)

#define USER_PDE      32
#define USER_BASE     0x08000000u
#define USER_LIMIT    0x08400000u

typedef struct {
    unsigned int physicalAddress;
    unsigned int flags;
} page_entry_info_t;

page_entry_info_t getPageAt(void *virt);
void             updatePageAt(void *virt, page_entry_info_t info);

unsigned int vmm_create_address_space(void);
int          vmm_map_user_page(unsigned int pd_phys, unsigned int virt,
                               unsigned int phys, unsigned int flags);
void         vmm_destroy_address_space(unsigned int pd_phys);
void *       vmm_scratch_map_page(unsigned int phys);
void         vmm_scratch_unmap_page(void);

void         vmm_init(void);
int          vmm_map_page(unsigned int virt, unsigned int phys, unsigned int flags);
void         vmm_unmap_page(unsigned int virt);
unsigned int vmm_get_physical(unsigned int virt);
int          vmm_user_range_valid(unsigned int pd_phys, const void *ptr,
                                   unsigned int len, int write);

#endif
