#include "drivers/io.h"
#include "drivers/keyboard.h"
#include "drivers/pic.h"
#include "drivers/driver.h"
#include "drivers/idt.h"
#include "drivers/timer.h"
#include "tty/tty.h"
#include "multiboot.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/heap.h"
#include "fs/vfs.h"
#include "ipc/ipc.h"
#include "sched/sched.h"
#include <stdint.h>

extern void set_gdt(unsigned short limit, unsigned int base);
extern void load_idt(unsigned int idt_ptr);
extern void load_tss(unsigned short sel);
extern void syscall_stub(void);

extern const driver_t pic_driver;
extern const driver_t timer_driver;
extern const driver_t keyboard_driver;

struct GdtDescriptor {
    unsigned short limit_low;
    unsigned short base_low;
    unsigned char  base_middle;
    unsigned char  access;
    unsigned char  granularity;
    unsigned char  base_high;
} __attribute__((packed));

struct Tss {
    unsigned short prev, r1;
    unsigned int   esp0;
    unsigned short ss0, r2;
    unsigned int   esp1; unsigned short ss1, r3;
    unsigned int   esp2; unsigned short ss2, r4;
    unsigned int   cr3, eip, eflags, eax, ecx, edx, ebx, esp, ebp, esi, edi;
    unsigned short es, cs, ss, ds, fs, gs, ldt;
    unsigned short r5;
    unsigned char  pad[14];
    unsigned short io_base;
} __attribute__((packed));

static struct GdtDescriptor gdt[6];
static struct Tss tss;

void set_tss_esp0(unsigned int esp0) {
    tss.esp0 = esp0;
}

static void encode_gdt_entry(int index, unsigned int base, unsigned int limit, unsigned char access, unsigned char granularity) {
    gdt[index].base_low     = (base & 0xFFFF);
    gdt[index].base_middle  = ((base >> 16) & 0xFF);
    gdt[index].base_high    = ((base >> 24) & 0xFF);
    gdt[index].limit_low    = (limit & 0xFFFF);
    gdt[index].granularity  = ((limit >> 16) & 0x0F);
    gdt[index].granularity |= (granularity & 0xF0);
    gdt[index].access       = access;
}

void init_gdt(void) {
    encode_gdt_entry(0, 0, 0, 0, 0);
    encode_gdt_entry(1, 0, 0xFFFFF, 0x9A, 0xC0);
    encode_gdt_entry(2, 0, 0xFFFFF, 0x92, 0xC0);
    encode_gdt_entry(3, 0, 0xFFFFF, 0xFA, 0xC0);
    encode_gdt_entry(4, 0, 0xFFFFF, 0xF2, 0xC0);
    encode_gdt_entry(5, (unsigned int)&tss, 103, 0x89, 0x00);

    tss.ss0 = 0x10;

    set_gdt(sizeof(gdt) - 1, (unsigned long)gdt);
}

struct IdtDescriptor {
    unsigned short offset_lowerbits;
    unsigned short selector;
    unsigned char  zero;
    unsigned char  type_attr;
    unsigned short offset_higherbits;
} __attribute__((packed));
struct IdtPointer {
    unsigned short limit;
    unsigned long base;
} __attribute__((packed));
static struct IdtDescriptor idt[256];
static struct IdtPointer idtr;

static void encode_idt_entry(unsigned char vector, unsigned int handler, unsigned short selector, unsigned char flags) {
    idt[vector].offset_lowerbits  = (handler & 0xFFFF);
    idt[vector].offset_higherbits = ((handler >> 16) & 0xFFFF);
    idt[vector].selector          = selector;
    idt[vector].zero              = 0;
    idt[vector].type_attr         = flags;
}

static void (*interrupt_handlers[256])(void);

void set_interrupt_handler(unsigned char num, void (*base)(), unsigned short selector, unsigned char flags) {
    encode_idt_entry(num, (unsigned long)base, selector, flags);
}

void register_interrupt_handler(unsigned char num, void (*handler)(void)) {
    interrupt_handlers[num] = handler;
}

void *get_interrupt_handler(unsigned char num) {
    return interrupt_handlers[num];
}

void irq_handler_c(unsigned int vector) {
    if (interrupt_handlers[vector])
        interrupt_handlers[vector]();
    if (vector >= 0x28) outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

struct Registers {
    unsigned int edi, esi, ebp, esp;
    unsigned int ebx, edx, ecx, eax;
    unsigned int vector;
    unsigned int error_code;
    unsigned int eip, cs, eflags;
};

extern void default_exception_handler(void);
extern void (*exc_stub_pointers[32])(void);
extern unsigned char _kernel_end[];

static void print_hex(unsigned int val);
static void syscall_handler(struct Registers *r);

static const char *exception_names[32] = {
    "Divide Error (#DE)",
    "Debug (#DB)",
    "NMI",
    "Breakpoint (#BP)",
    "Overflow (#OF)",
    "BOUND Range Exceeded (#BR)",
    "Invalid Opcode (#UD)",
    "Device Not Available (#NM)",
    "Double Fault (#DF)",
    "Coprocessor Segment Overrun",
    "Invalid TSS (#TS)",
    "Segment Not Present (#NP)",
    "Stack-Segment Fault (#SS)",
    "General Protection (#GP)",
    "Page Fault (#PF)",
    "Reserved",
    "x87 FPU Error (#MF)",
    "Alignment Check (#AC)",
    "Machine Check (#MC)",
    "SIMD FP Exception (#XM)",
    "Virtualization Exception (#VE)",
    "Control Protection (#CP)",
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved"
};

static int kernel_text(unsigned int addr) {
    return addr >= 0x100000 && addr < (unsigned int)_kernel_end;
}

static void print_dec(unsigned int val) {
    char buf[11];
    int i = 10;
    buf[10] = 0;
    do { buf[--i] = '0' + val % 10; val /= 10; } while (val);
    tty_puts(buf + i);
}

static void print_reg(const char *name, unsigned int val) {
    tty_puts(name);
    tty_puts("=0x");
    print_hex(val);
}

static void stack_trace(struct Registers *r) {
    unsigned int fp;
    int i;

    tty_puts("Stack trace:\n");
    tty_puts("  #0 0x"); print_hex(r->eip); tty_puts("\n");

    fp = r->ebp;
    for (i = 1; i < 10; i++) {
        unsigned int ret;
        if (!fp || (fp & 3) || fp < 0x1000 || fp >= 0x8000000) break;
        ret = ((unsigned int *)fp)[1];
        if (!kernel_text(ret)) break;
        tty_puts("  #"); print_dec(i); tty_puts(" 0x"); print_hex(ret); tty_puts("\n");
        fp = ((unsigned int *)fp)[0];
    }
}

void exception_handler_c(struct Registers *r) {
    unsigned int cr0, cr2, cr3;

    if (r->vector == 0x80) {
        syscall_handler(r);
        return;
    }

    __asm__ __volatile__("mov %%cr0, %0" : "=r"(cr0));
    __asm__ __volatile__("mov %%cr2, %0" : "=r"(cr2));
    __asm__ __volatile__("mov %%cr3, %0" : "=r"(cr3));

    tty_switch(0);

    if (r->vector == 3) {
        tty_puts("[BREAKPOINT]\n");
        print_reg("EIP", r->eip); tty_puts("  ");
        print_reg("EBP", r->ebp); tty_puts("  ");
        print_reg("ESP", r->esp); tty_puts("\n");
        stack_trace(r);
        return;
    }

    tty_puts("\n*** PANIC: ");
    tty_puts(r->vector < 32 ? exception_names[r->vector] : "Unknown");
    tty_puts(" ***\n");

    tty_puts("  ");
    tty_puts("vector="); print_hex(r->vector);
    tty_puts("  error="); print_hex(r->error_code); tty_puts("\n");

    tty_puts("  ");
    print_reg("EIP", r->eip);   tty_puts("  ");
    print_reg("CS", r->cs);     tty_puts("  ");
    print_reg("EFLAGS", r->eflags); tty_puts("\n");

    tty_puts("  ");
    print_reg("EAX", r->eax); tty_puts("  ");
    print_reg("EBX", r->ebx); tty_puts("  ");
    print_reg("ECX", r->ecx); tty_puts("  ");
    print_reg("EDX", r->edx); tty_puts("\n");

    tty_puts("  ");
    print_reg("ESI", r->esi); tty_puts("  ");
    print_reg("EDI", r->edi); tty_puts("  ");
    print_reg("EBP", r->ebp); tty_puts("  ");
    print_reg("ESP", r->esp); tty_puts("\n");

    tty_puts("  ");
    print_reg("CR0", cr0); tty_puts("  ");
    print_reg("CR2", cr2); tty_puts("  ");
    print_reg("CR3", cr3); tty_puts("\n");

    if (r->vector == 14) {
        tty_puts("  PF: fault at 0x"); print_hex(cr2);
        tty_puts(r->error_code & 1 ? ", present" : ", not-present");
        tty_puts(r->error_code & 2 ? ", write" : ", read");
        tty_puts(r->error_code & 4 ? ", user" : ", kernel");
        if (r->error_code & 8) tty_puts(", ifetch");
        tty_puts("\n");
    }

    if (r->vector == 13) {
        tty_puts("  GP: selector=0x"); print_hex(r->error_code & 0xFFFC); tty_puts("\n");
    }

    stack_trace(r);

    tty_puts("*** system halted ***\n");
    for (;;) __asm__ __volatile__("cli; hlt");
}

void init_idt(void) {
    idtr.limit = (sizeof(struct IdtDescriptor) * 256) - 1;
    idtr.base  = (unsigned long)&idt;

    for (int i = 0; i < 256; i++)
        encode_idt_entry(i, (unsigned long)default_exception_handler, 0x08, 0x8E);

    for (int i = 0; i < 32; i++)
        encode_idt_entry(i, (unsigned long)exc_stub_pointers[i], 0x08, 0x8E);

    load_idt((unsigned long)&idtr);
}

extern void enable_paging(void);
extern void load_cr3(unsigned long);

unsigned int page_directory[1024] __attribute__((aligned(4096)));
static unsigned int page_table[1024] __attribute__((aligned(4096)));

void init_paging(void) {
    for (int i = 0; i < 1024; i++)
        page_table[i] = (i * PAGE_SIZE) | PTE_PRESENT | PTE_WRITABLE;
    for (int i = 0; i < 1024; i++)
        page_directory[i] = 0;

    page_directory[0] = ((unsigned long)(uintptr_t)page_table) |
                        PDE_PRESENT | PDE_WRITABLE;

    load_cr3((unsigned long)(uintptr_t)page_directory);
}

static void print_hex(unsigned int val) {
    char hex[] = "0123456789ABCDEF";
    char buf[9];
    for (int i = 7; i >= 0; i--)
        buf[7-i] = hex[(val >> (i*4)) & 0xF];
    buf[8] = 0;
    tty_puts(buf);
}

static void print_mmap(multiboot_info_t *mbi) {
    multiboot_mmap_entry_t *mmap = (multiboot_mmap_entry_t *)mbi->mmap_addr;
    unsigned int mmap_end = (unsigned long)mmap + mbi->mmap_length;
    tty_puts("Memory map:\n");
    while ((unsigned long)mmap < mmap_end) {
        tty_puts("  Base: 0x");
        print_hex(mmap->base_addr_high); print_hex(mmap->base_addr_low);
        tty_puts(" Len: 0x");
        print_hex(mmap->length_high); print_hex(mmap->length_low);
        tty_puts(" Type: ");

        const char *type_str = "UNKNOWN";
        if (mmap->type == 1) type_str = "AVAILABLE";
        else if (mmap->type == 2) type_str = "RESERVED";
        else if (mmap->type == 3) type_str = "ACPI_RECLAIM";
        else if (mmap->type == 4) type_str = "ACPI_NVS";
        else if (mmap->type == 5) type_str = "BAD_RAM";
        tty_puts(type_str);
        tty_puts("\n");

        mmap = (multiboot_mmap_entry_t *)((unsigned long)mmap + mmap->size + 4);
    }
}

#define SYS_READ      3
#define SYS_WRITE     4
#define SYS_OPEN      5
#define SYS_CLOSE     6
#define SYS_EXIT      1
#define SYS_GETPID    20
#define SYS_GETDENTS  141
#define SYS_STAT      106
#define SYS_SLEEP     162
#define SYS_IPC_SEND  200
#define SYS_IPC_RECV  201
#define SYS_CLEAR     202

static void sys_exit(void) {
    thread_t *self = sched_current_ptr;

    vfs_close_owner(self->id);
    self->stdin_fd = -1;
    self->stdout_fd = -1;

    if (self->page_directory) {
        load_cr3((unsigned long)page_directory);
        vmm_destroy_address_space(self->page_directory);
        self->page_directory = 0;
    }

    self->state = THREAD_STOPPED;
    for (;;) __asm__ __volatile__("sti; hlt");
}

static int sys_read(int fd, void *buf, unsigned int len) {
    thread_t *self = sched_current_ptr;
    int actual = fd == 0 ? self->stdin_fd : fd;
    int result;

    if (!len) return 0;
    if (len > 512) len = 512;
    if (!vmm_user_range_valid(self->page_directory, buf, len, 1)) return -1;
    if (actual < 0) return -1;
    if (actual != self->stdin_fd)
        return vfs_read(actual, buf, len, self->id);

    do {
        result = vfs_read(actual, buf, len, self->id);
        if (result) return result;
        sched_sleep(1);
    } while (1);
}

static int sys_write(const char *buf, unsigned int len) {
    thread_t *self = sched_current_ptr;

    if (!len) return 0;
    if (len > 512) len = 512;
    if (!vmm_user_range_valid(self->page_directory, buf, len, 0)) return -1;
    return self->stdout_fd >= 0 ?
        vfs_write(self->stdout_fd, buf, len, self->id) : -1;
}

static int sys_clear(void) {
    tty_clear_to((unsigned int)sched_current_ptr->tty);
    return 0;
}

static int user_path_valid(const char *path) {
    thread_t *self = sched_current_ptr;

    if (!path) return 0;
    for (unsigned int i = 0; i < VFS_PATH_MAX; i++) {
        if (!vmm_user_range_valid(self->page_directory, path + i, 1, 0))
            return 0;
        if (!path[i]) return 1;
    }
    return 0;
}

static int sys_open(const char *path, unsigned int flags) {
    thread_t *self = sched_current_ptr;
    if (!user_path_valid(path)) return -1;
    return vfs_open(path, flags, (unsigned int)self->tty, self->id);
}

static int sys_close(int fd) {
    thread_t *self = sched_current_ptr;
    if (fd < 0 || fd == self->stdin_fd || fd == self->stdout_fd) return -1;
    return vfs_close(fd, self->id);
}

static int sys_getdents(const char *path, char *buf,
                         unsigned int len, unsigned int recursive) {
    thread_t *self = sched_current_ptr;

    if (!user_path_valid(path) || !len ||
        !vmm_user_range_valid(self->page_directory, buf, len, 1)) return -1;
    if (recursive) return vfs_list_tree_text(path, buf, len);
    return vfs_list_text(path, buf, len);
}

static int sys_stat(const char *path, vfs_stat_t *stat) {
    thread_t *self = sched_current_ptr;

    if (!user_path_valid(path) ||
        !vmm_user_range_valid(self->page_directory, stat, sizeof(*stat), 1))
        return -1;
    return vfs_stat(path, stat);
}

static int sys_ipc_send(unsigned int to, const void *buf, unsigned int len) {
    thread_t *self = sched_current_ptr;
    if (!len || len > IPC_MESSAGE_SIZE ||
        !vmm_user_range_valid(self->page_directory, buf, len, 0)) return -1;
    return ipc_send(self->id, to, buf, len);
}

static int sys_ipc_recv(void *buf, unsigned int len) {
    thread_t *self = sched_current_ptr;
    unsigned int from;
    int result;

    if (!len || len > IPC_MESSAGE_SIZE ||
        !vmm_user_range_valid(self->page_directory, buf, len, 1)) return -1;
    do {
        result = ipc_recv(self->id, buf, len, &from);
        if (result) return result;
        sched_sleep(1);
    } while (1);
}

static void syscall_handler(struct Registers *r) {
    switch (r->eax) {
    case SYS_EXIT:      sys_exit(); break;
    case SYS_READ:      r->eax = sys_read(r->ebx, (void *)(uintptr_t)r->ecx, r->edx); break;
    case SYS_WRITE:     r->eax = sys_write((const char *)(uintptr_t)r->ebx, r->ecx); break;
    case SYS_CLEAR:     r->eax = sys_clear(); break;
    case SYS_OPEN:      r->eax = sys_open((const char *)(uintptr_t)r->ebx, r->ecx); break;
    case SYS_CLOSE:     r->eax = sys_close(r->ebx); break;
    case SYS_GETPID:    r->eax = sched_current_ptr->id; break;
    case SYS_GETDENTS:  r->eax = sys_getdents((const char *)(uintptr_t)r->ebx,
                                               (char *)(uintptr_t)r->ecx, r->edx, r->esi); break;
    case SYS_STAT:      r->eax = sys_stat((const char *)(uintptr_t)r->ebx,
                                          (vfs_stat_t *)(uintptr_t)r->ecx); break;
    case SYS_SLEEP:     sched_sleep(r->ebx); r->eax = 0; break;
    case SYS_IPC_SEND:  r->eax = sys_ipc_send(r->ebx, (const void *)(uintptr_t)r->ecx, r->edx); break;
    case SYS_IPC_RECV:  r->eax = sys_ipc_recv((void *)(uintptr_t)r->ebx, r->ecx); break;
    default:            r->eax = -1; break;
    }

    r->eflags |= 0x200;
}

#define USER_STACK_TOP  0x08040000
#define USER_CS         0x1B
#define USER_DS         0x23
#define USER_EFLAGS     0x202u

static thread_t *create_process(unsigned int img, unsigned int size, int tty) {
    unsigned int pd = vmm_create_address_space();
    unsigned int pages;
    unsigned int kstack;
    unsigned int *frame;
    thread_t *thread;

    if (!pd || !size) return 0;
    pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    for (unsigned int i = 0; i < pages; i++) {
        unsigned int phys = allocPage();
        unsigned int chunk;
        unsigned char *dst;
        const unsigned char *src;

        if (!phys) goto fail;
        chunk = size - i * PAGE_SIZE;
        if (chunk > PAGE_SIZE) chunk = PAGE_SIZE;
        dst = vmm_scratch_map_page(phys);
        src = (const unsigned char *)(uintptr_t)(img + i * PAGE_SIZE);
        for (unsigned int j = 0; j < PAGE_SIZE; j++) dst[j] = j < chunk ? src[j] : 0;
        vmm_scratch_unmap_page();
        if (vmm_map_user_page(pd, USER_BASE + i * PAGE_SIZE, phys,
                              PTE_PRESENT | PTE_WRITABLE) != 0) {
            pmm_free_page(phys);
            goto fail;
        }
    }

    {
        unsigned int sphys = allocPage();
        unsigned char *sdst;
        if (!sphys) goto fail;
        sdst = vmm_scratch_map_page(sphys);
        for (unsigned int j = 0; j < PAGE_SIZE; j++) sdst[j] = 0;
        vmm_scratch_unmap_page();
        if (vmm_map_user_page(pd, USER_STACK_TOP - PAGE_SIZE, sphys,
                              PTE_PRESENT | PTE_WRITABLE) != 0) {
            pmm_free_page(sphys);
            goto fail;
        }
    }

    kstack = (unsigned int)kmalloc(PAGE_SIZE);
    if (!kstack) goto fail;
    frame = (unsigned int *)(kstack + PAGE_SIZE) - 14;
    for (unsigned int i = 0; i < 8; i++) frame[i] = 0;
    frame[8] = 0x20;
    frame[9] = USER_BASE;
    frame[10] = USER_CS;
    frame[11] = USER_EFLAGS;
    frame[12] = USER_STACK_TOP;
    frame[13] = USER_DS;

    thread = sched_add_context(0, (unsigned int)frame, pd,
                               kstack + PAGE_SIZE, tty);
    if (!thread) {
        kfree((void *)kstack);
        goto fail;
    }
    thread->stdin_fd = vfs_open("/dev/tty", VFS_O_READ | VFS_O_WRITE,
                                (unsigned int)tty, thread->id);
    if (thread->stdin_fd < 0) {
        thread->state = THREAD_STOPPED;
        kfree((void *)kstack);
        goto fail;
    }
    thread->stdout_fd = thread->stdin_fd;
    return thread;

fail:
    vmm_destroy_address_space(pd);
    return 0;
}

static int paging_x = 10;

static int paging_read(void) {
    return paging_x == 10 ? 1 : 0;
}

static void copy_page(void *dst, const void *src) {
    unsigned int *d = (unsigned int *)dst;
    const unsigned int *s = (const unsigned int *)src;
    for (unsigned int i = 0; i < PAGE_SIZE / 4; i++)
        d[i] = s[i];
}

static void testPaging(void) {
    unsigned int old_page = (unsigned int)&paging_x / PAGE_SIZE * PAGE_SIZE;
    unsigned int new_page = allocPage();
    page_entry_info_t info;

    if (!new_page) {
        tty_puts("Paging test: unavailable\n");
        return;
    }
    copy_page((void *)new_page, (void *)old_page);

    unsigned int *new_ptr = (unsigned int *)(new_page + ((unsigned int)&paging_x - old_page));
    *new_ptr = 5;

    tty_puts("Paging test: ");
    tty_put_char('0' + paging_read()); tty_puts(". ");

    info = getPageAt(&paging_x);
    info.physicalAddress = new_page;
    updatePageAt(&paging_x, info);
    tty_put_char('0' + paging_read()); tty_puts(". ");

    info.physicalAddress = old_page;
    updatePageAt(&paging_x, info);
    tty_put_char('0' + paging_read()); tty_puts(".\n");
    pmm_free_page(new_page);
}

static int copy_info(const char *text, void *buf, unsigned int len,
                     unsigned int offset) {
    unsigned int total = 0;
    unsigned int count;
    char *dst = (char *)buf;

    while (text[total]) total++;
    if (offset >= total) return 0;
    count = total - offset;
    if (count > len) count = len;
    for (unsigned int i = 0; i < count; i++) dst[i] = text[offset + i];
    return (int)count;
}

static unsigned int append_decimal(char *buf, unsigned int pos,
                                   unsigned int value) {
    char digits[10];
    unsigned int count = 0;

    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    while (count) buf[pos++] = digits[--count];
    return pos;
}

static int proc_status_read(unsigned int pid, void *buf, unsigned int len,
                            unsigned int offset) {
    if (pid == 1)
        return copy_info("Name: shell\nPid: 1\nType: process\n", buf, len, offset);
    return copy_info("Name: service\nPid: 2\nType: process\n", buf, len, offset);
}

static int meminfo_read(unsigned int context, void *buf, unsigned int len,
                        unsigned int offset) {
    char text[64];
    unsigned int pos = 0;
    const char *prefix = "MemTotal: ";

    (void)context;
    while (*prefix) text[pos++] = *prefix++;
    pos = append_decimal(text, pos, pmm_get_total_pages() * 4);
    text[pos++] = 'K';
    text[pos++] = '\n';
    prefix = "MemFree: ";
    while (*prefix) text[pos++] = *prefix++;
    pos = append_decimal(text, pos, pmm_get_free_pages() * 4);
    text[pos++] = 'K';
    text[pos++] = '\n';
    text[pos] = 0;
    return copy_info(text, buf, len, offset);
}

static const char *module_basename(const char *name, unsigned int index) {
    const char *base = name;
    if (name) {
        while (*name) {
            if (*name == '/') base = name + 1;
            name++;
        }
        if (*base) return base;
    }
    return index == 0 ? "user.bin" : "module";
}

static void mount_boot_modules(multiboot_info_t *mbi) {
    if (!(mbi->flags & (1u << 3))) return;

    multiboot_module_t *mods = (multiboot_module_t *)(uintptr_t)mbi->mods_addr;
    for (unsigned int i = 0; i < mbi->mods_count; i++) {
        const char *name = (const char *)(uintptr_t)mods[i].string;
        vfs_mount_boot(module_basename(name, i),
                       (const void *)(uintptr_t)mods[i].mod_start,
                       mods[i].mod_end - mods[i].mod_start);
    }
}

void kmain(unsigned int magic, unsigned int mbi_addr) {
    multiboot_info_t *mbi = (multiboot_info_t *)(uintptr_t)mbi_addr;

    init_gdt();
    load_tss(0x28);
    init_idt();

    driver_register(&pic_driver);
    driver_register(&timer_driver);
    driver_register(&keyboard_driver);
    driver_init_all();

    tty_init();
    vfs_init();
    ipc_init();
    tty_clear_screen();
    tty_update_cursor();

    if (magic != MULTIBOOT_MAGIC || !mbi || !(mbi->flags & (1u << 6))) {
        tty_puts("No usable memory map\n");
        for (;;) __asm__ __volatile__("cli; hlt");
    }
    print_mmap(mbi);
    if (pmm_init(mbi) != 0) {
        tty_puts("No usable memory\n");
        for (;;) __asm__ __volatile__("cli; hlt");
    }
    tty_puts("PMM: total=");
    print_hex(pmm_get_total_pages());
    tty_puts(" free=");
    print_hex(pmm_get_free_pages());
    tty_puts("\n");

    init_paging();
    enable_paging();
    vmm_init();
    if (heap_init() != 0) {
        tty_puts("Heap initialization failed\n");
        for (;;) __asm__ __volatile__("cli; hlt");
    }
    testPaging();

    sched_init();
    vfs_mkdir("/proc/1", VFS_TYPE_PROCESS);
    vfs_mkdir("/proc/2", VFS_TYPE_PROCESS);
    vfs_register_info("/proc/1/status", VFS_TYPE_PROCESS, proc_status_read, 1);
    vfs_register_info("/proc/2/status", VFS_TYPE_PROCESS, proc_status_read, 2);
    vfs_register_info("/proc/meminfo", VFS_TYPE_INFO, meminfo_read, 0);
    mount_boot_modules(mbi);

    int have_process = 0;
    if ((mbi->flags & (1u << 3)) && mbi->mods_count) {
        multiboot_module_t *mod = (multiboot_module_t *)(uintptr_t)mbi->mods_addr;
        unsigned int size = mod->mod_end - mod->mod_start;
        if (create_process(mod->mod_start, size, 0)) have_process = 1;
        if (create_process(mod->mod_start, size, 1)) have_process = 1;
    }

    set_interrupt_handler(0x80, syscall_stub, 0x08, 0xEE);

    tty_puts("Kernel ready\n");
    tty_puts(have_process ? "userspace: shell on tty0, service on tty1\n"
                          : "userspace: no multiboot module\n");

    __asm__ __volatile__("sti");

    while (1) __asm__ __volatile__("hlt");
}
