int video_index=0;

// ---------- entry -----------

static inline void outb(unsigned short port, unsigned char val) {
    __asm__ __volatile__ ( "outb %0, %1" : : "a"(val), "Nd"(port) );
}

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ __volatile__ ( "inb %1, %0" : "=a"(ret) : "Nd"(port) );
    return ret;
}

void pic_remap(void) {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);

    outb(0x21, 0x20);
    outb(0xA1, 0x28);

    outb(0x21, 0x04);
    outb(0xA1, 0x02);

    outb(0x21, 0x01);
    outb(0xA1, 0x01);

    outb(0x21, 0xFD);
    outb(0xA1, 0xFF);
}

// ------------ TTY -----------

struct TTY {
  char buffer[4000];
  int video_index;
};
struct TTY terminals[3];
int current_tty = 0;

void update_cursor(void) {
    unsigned short position = video_index / 2;

    outb(0x3D4, 0x0F);
    outb(0x3D5, (unsigned char)(position & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (unsigned char)((position >> 8) & 0xFF));
}

void switch_tty(unsigned int tty){
  if (tty == current_tty) {
    return;
  }
  char *video_memory = (char*)0xB8000;
  for (int i = 0; i < 4000; i++) {
    terminals[current_tty].buffer[i] = video_memory[i];
  }
  terminals[current_tty].video_index = video_index;

  current_tty = tty;

  for (int i = 0; i < 4000; i++) {
    video_memory[i] = terminals[current_tty].buffer[i];
  }
  video_index = terminals[current_tty].video_index;

  update_cursor();
}

void init_all_ttys(void) {
  for (int t = 0; t < 3; t++) {
    for (int i = 0; i < 4000; i += 2) {
      terminals[t].buffer[i] = ' ';
      terminals[t].buffer[i + 1] = 0x07;
    }
    terminals[t].video_index = 0;
  }
  terminals[0].video_index = 4;
}

// --------- keyboard, cursor -----------

unsigned char kbdus[128] = {
  0,  27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
  '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
  0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',   0,
  '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',   0, '*',   0, ' ', 0
};

void check_space_limit(void) {
  if (video_index < 4000) { return; }

  char *video_memory = (char*)0xB8000;
  for (int i = 0; i < 3840; i++) {
    video_memory[i] = video_memory[i + 160];
  }

  for (int i = 3840; i < 4000; i += 2) {
    video_memory[i] = ' ';
    video_memory[i + 1] = 0x07;
  }

  video_index = 3840;
}

void keyboard_handler(void) {
  unsigned char scancode = inb(0x60);
  char *video_memory = (char*)0xB8000;

  if (scancode < 128) {
    switch (scancode) {
      case 0x1C:
        video_index = ((video_index / 160) + 1) * 160;
        break;
      case 0x0E:
        if (video_index > 0) {
            video_index -= 2;
            video_memory[video_index] = ' ';
            video_memory[video_index + 1] = 0x07;
        }
        break;
      case 0x0F:
        for (int i = 0; i < 4; i++) {
          video_memory[video_index] = ' ';
          video_memory[video_index + 1] = 0x0E;
          video_index += 2;
        }
        break;

      case 0x3B:
        switch_tty(0);
        break;
      case 0x3C:
        switch_tty(1);
        break;
      case 0x3D:
        switch_tty(2);
        break;

      default:
        {
          unsigned char ascii = kbdus[scancode];
          if (ascii != 0) {
            video_memory[video_index] = ascii;
            video_memory[video_index + 1] = 0x0E;
            video_index += 2;
          }
        }
        break;
    }
    check_space_limit();
    update_cursor();
  }
  outb(0x20, 0x20);
}

// --------- gdt -----------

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
struct GdtDescriptor gdt[3];

void encode_gdt_entry(int index, unsigned int base, unsigned int limit, unsigned char access, unsigned char granularity) {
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

    set_gdt(sizeof(gdt) - 1, (unsigned long)gdt);
}

// ---------- idt ----------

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

void encode_idt_entry(unsigned char vector, unsigned int handler, unsigned char flags) {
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
    } else {
        video_memory[0] = '!'; video_memory[1] = 0x4F;
        while(1) {}
    }
}

extern void default_exception_handler(void);
extern void exception_handler_0(void);
extern void exception_handler_13(void);
extern void exception_handler_20(void);
extern void exception_handler_21(void);

void init_idt(void){
    idtr.limit = (sizeof(struct IdtDescriptor) * 256) - 1;
    idtr.base  = (unsigned long)&idt;

    for (int i = 0; i < 256; i++) {
        encode_idt_entry(i, (unsigned long)default_exception_handler, 0x8E);
    }

    encode_idt_entry(0,  (unsigned long)exception_handler_0,  0x8E);
    encode_idt_entry(13, (unsigned long)exception_handler_13, 0x8E);
    encode_idt_entry(0x20,  (unsigned long)exception_handler_20, 0x8E);
    encode_idt_entry(0x21,  (unsigned long)exception_handler_21, 0x8E);

    load_idt((unsigned long)&idtr);
}

// ----------- paging -----------
extern void load_page_directory(unsigned int page_directory);
extern void enable_paging(void);

unsigned int page_directory[1024] __attribute__((aligned(4096)));
unsigned int page_table[1024] __attribute__((aligned(4096)));

void init_paging(void){
  for(int i = 0; i < 1024; i++){
    page_table[i] = (i*4096) | 3;
  }
  for(int i = 0; i < 1024; i++){
    page_directory[i] = 0;
  }

  page_directory[0] = ((unsigned long)page_table) | 3;
  load_page_directory((unsigned long)page_directory);
  enable_paging();
}

// ----------- kmain() -----------

void clear_screen(void) {
    char *video_memory = (char*)0xB8000;

    for (int i = 0; i < 4000; i += 2) {
        video_memory[i] = ' ';
        video_memory[i + 1] = 0x07;
    }

    video_index = 0;
}

void kmain(void) {
    init_gdt();
    init_idt();
    pic_remap();

    init_all_ttys();
    clear_screen();

    char *video_memory = (char*)0xB8000;
    update_cursor();

    __asm__ __volatile__("sti");
    while(1) {}
}
