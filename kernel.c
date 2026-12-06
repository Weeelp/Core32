#include "drivers/io.h"
#include "drivers/keyboard.h"
#include "drivers/pic.h"
#include "tty/tty.h"
#include "multiboot.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/heap.h"
#include <stdint.h>

#define PAGE_PRESENT  (1u << 0)
#define PAGE_WRITABLE (1u << 1)

// >> gdt

extern void set_gdt(unsigned short limit, unsigned int base);
extern void load_idt(unsigned int idt_ptr);

struct GdtDescriptor {
    unsigned short limit_low;
    unsigned short base_low;
    unsigned char  base_middle;
    unsigned char  access;
    unsigned char  granularity;
    unsigned char  base_high;
} __attribute__((packed));
struct GdtDescriptor gdt[5];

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
    encode_gdt_entry(3, 0, 0xFFFFF, 0x9A, 0xA0);
    encode_gdt_entry(4, 0, 0xFFFFF, 0x92, 0xA0);

    set_gdt(sizeof(gdt) - 1, (unsigned long)gdt);
}

// >> idt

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
struct IdtDescriptor idt[256];
struct IdtPointer idtr;

static void encode_idt_entry(unsigned char vector, unsigned int handler, unsigned char flags) {
    idt[vector].offset_lowerbits  = (handler & 0xFFFF);
    idt[vector].offset_higherbits = ((handler >> 16) & 0xFFFF);
    idt[vector].selector          = 0x08;
    idt[vector].zero              = 0;
    idt[vector].type_attr         = flags;
}

void exception_handler_c(unsigned int interrupt_number) {
    char *video_memory = (char*)0xB8000;

    if (interrupt_number == 0) {
        video_memory[0] = 'Z'; video_memory[1] = 0x4F;
        while(1) {}
    } else if (interrupt_number == 13) {
        video_memory[0] = 'G'; video_memory[1] = 0x4F;
        while(1) {}
    } else if (interrupt_number == 0x20) {
        outb(0x20, 0x20);
        return;
    } else if (interrupt_number == 0x21) {
        keyboard_handler();
        return;
    }

    video_memory[0] = '!'; video_memory[1] = 0x4F;
    while(1) {}
}

extern void default_exception_handler(void);
extern void exception_handler_0(void);
extern void exception_handler_13(void);
extern void exception_handler_14(void);
extern void exception_handler_20(void);
extern void exception_handler_21(void);

void page_fault_handler_c(unsigned int error_code) {
    char *video_memory = (char*)0xB8000;
    unsigned int cr2;
    __asm__ __volatile__("mov %%cr2, %0" : "=r"(cr2));

    char hex[] = "0123456789ABCDEF";
    char buf[9];
    for (int i = 7; i >= 0; i--)
        buf[7-i] = hex[(cr2 >> (i*4)) & 0xF];
    buf[8] = 0;

    video_memory[0] = 'P'; video_memory[1] = 0x4F;
    video_memory[2] = 'F'; video_memory[3] = 0x4F;
    video_memory[4] = ' '; video_memory[5] = 0x4F;
    for (int i = 0; i < 8; i++) {
        video_memory[6 + i*2] = buf[i];
        video_memory[6 + i*2 + 1] = 0x4F;
    }

    for (int i = 7; i >= 0; i--)
        buf[7-i] = hex[(error_code >> (i*4)) & 0xF];
    for (int i = 0; i < 8; i++) {
        video_memory[30 + i*2] = buf[i];
        video_memory[30 + i*2 + 1] = 0x4F;
    }

    for (int i = 0; i < 8; i++) outb(0x3F8, buf[i]);
    outb(0x3F8, '\n');

    while(1) {}
}

void init_idt(void) {
    idtr.limit = (sizeof(struct IdtDescriptor) * 256) - 1;
    idtr.base  = (unsigned long)&idt;

    for (int i = 0; i < 256; i++)
        encode_idt_entry(i, (unsigned long)default_exception_handler, 0x8E);

    encode_idt_entry(0,    (unsigned long)exception_handler_0,    0x8E);
    encode_idt_entry(13,   (unsigned long)exception_handler_13,   0x8E);
    encode_idt_entry(14,   (unsigned long)exception_handler_14,   0x8E);
    encode_idt_entry(0x20, (unsigned long)exception_handler_20,   0x8E);
    encode_idt_entry(0x21, (unsigned long)exception_handler_21,   0x8E);

    load_idt((unsigned long)&idtr);
}

// >> paging init (initial identity map)

extern void enable_paging(void);
extern void load_cr3(unsigned long);
// extern void enter_long_mode(void);

// uint64_t pml4[512] __attribute__((aligned(4096)));
// uint64_t pdpt[512] __attribute__((aligned(4096)));
unsigned int page_directory[1024] __attribute__((aligned(4096)));
unsigned int page_table[1024] __attribute__((aligned(4096)));

void init_paging(void) {
    for (int i = 0; i < 1024; i++)
        page_table[i] = (i * 4096) | PAGE_PRESENT | PAGE_WRITABLE;
    for (int i = 0; i < 1024; i++)
        page_directory[i] = 0;

    page_directory[0] = ((unsigned long)(uintptr_t)page_table) | PAGE_PRESENT | PAGE_WRITABLE;

    load_cr3((unsigned long)(uintptr_t)page_directory);
    // enter_long_mode();
}

// >> helpers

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

// >> kmain()

void kmain(unsigned int magic, unsigned int mbi_addr) {
    multiboot_info_t *mbi = (multiboot_info_t *)(uintptr_t)mbi_addr;

    init_gdt();
    init_idt();
    pic_remap();

    tty_init();
    tty_clear_screen();
    tty_update_cursor();

    if (magic == MULTIBOOT_MAGIC && mbi && (mbi->flags & (1 << 6))) {
        print_mmap(mbi);
        pmm_init(mbi);
        tty_puts("PMM: total=");
        print_hex(pmm_get_total_pages());
        tty_puts(" free=");
        print_hex(pmm_get_free_pages());
        tty_puts("\n");
    } else {
        tty_puts("No multiboot mmap\n");
    }

    init_paging();
    enable_paging();

    vmm_init();
    heap_init();

    void *a = kmalloc(32);
    void *b = kmalloc(64);
    kfree(a);
    void *c = kmalloc(16);
    (void)b; (void)c;

    tty_puts("Kernel up\n");

    __asm__ __volatile__("sti");

    while(1) {}
}

/*
void kmain64(void) {
    // char *video = (char*)0xB8000;
    // video[0] = 'O'; video[1] = 0x0F;
    // video[2] = 'K'; video[3] = 0x0F;

    while (1) {}
}
*/
