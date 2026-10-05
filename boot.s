bits 32

extern kmain, exception_handler_c
global _start, set_gdt, load_idt, default_exception_handler
global exception_handler_0, exception_handler_13, exception_handler_20, exception_handler_21
global load_page_directory, enable_paging

section .multiboot
    align 4
    dd 0x1BADB002
    dd 0x00
    dd -(0x1BADB002 + 0x00)

section .text
_start:
    cli
    mov esp, stack_space
    and esp, 0xFFFFFFF0

    call kmain
    hlt

set_gdt:
    mov ax, [esp + 4]
    mov [gdtr], ax

    mov eax, [esp + 8]
    mov [gdtr + 2], eax

    lgdt [gdtr]
    jmp 0x08:.reload_cs

.reload_cs:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    ret

load_idt:
    mov edx, [esp + 4]
    lidt [edx]
    ret

default_exception_handler:
    cli
    pusha
    call exception_handler_c
    popa
    sti
    iretd

exception_handler_0:
    cli
    push 0x00
    push 0x00
    jmp all_interrupts_stub

exception_handler_13:
    cli
    push 0x0D
    jmp all_interrupts_stub

exception_handler_20:
    cli
    push 0x00
    push 0x20
    jmp all_interrupts_stub

exception_handler_21:
    cli
    push 0x00
    push 0x21
    jmp all_interrupts_stub

all_interrupts_stub:
    pusha

    mov eax, [esp + 32]
    push eax
    call exception_handler_c
    add esp, 4

    popa
    add esp, 8
    sti
    iretd

load_page_directory:
    mov eax, [esp+4]
    mov cr3, eax
    ret

enable_paging:
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax
    ret

section .data
align 4
gdtr:
    dw 0
    dd 0

section .bss
align 16
resb 16384
stack_space:
