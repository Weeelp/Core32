bits 32

extern kmain, exception_handler_c
global _start, set_gdt, load_idt, default_exception_handler
global exception_handler_0, exception_handler_13, exception_handler_20, exception_handler_21
global exception_handler_14
global load_cr3, enable_paging, boot_magic, boot_mbi
section .multiboot
    align 4
    dd 0x1BADB002
    dd 0x00
    dd -(0x1BADB002 + 0x00)

section .text
_start:
    cli

    ; Настраиваем стек
    mov esp, stack_space
    and esp, 0xFFFFFFF0

    ; Передаем аргументы GRUB через стек (calling convention)
    push ebx        ; mbi
    push eax        ; magic
    call kmain
    add esp, 8      ; очищаем стек после вызова
    hlt

set_gdt:
    mov ax, [esp + 4]
    mov [gdtr], ax

    mov eax, [esp + 8]
    mov [gdtr + 2], eax

    lgdt [gdtr]
    mov ax, 0x10
    jmp 0x08:.flush_cs

.flush_cs:
    call load_data_segments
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

exception_handler_14:
    cli
    push 0x0E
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

load_cr3:
    mov eax, [esp+4]
    mov cr3, eax
    ret

enable_paging:
    ; mov eax, cr4
    ; or eax, 1 << 5
    ; mov cr4, eax
    ;
    ; mov ecx, 0xC0000080
    ; rdmsr
    ; or eax, 1 << 8
    ; wrmsr

    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax
    ret

; enter_long_mode and 64-bit code commented out for 32-bit mode
; enter_long_mode:
;     jmp 0x18:long_mode_entry
;
; long_mode_entry:
;     mov ax, 0x20
;     call load_data_segments
;
;     call kmain64_asm
;     hlt
;
; [bits 64]
; kmain64_asm:
;     mov rax, 0xB8000
;     mov word [rax], 0x0F4F
;     mov word [rax+2], 0x0F4B
;     mov word [rax+4], 0x0F36
;     mov word [rax+6], 0x0F34
;
;     mov al, 'K'
;     mov dx, 0x3F8
;     out dx, al
;
; .loop:
;     hlt
;     jmp .loop
;
; [bits 32]

load_data_segments:
    ; ax = data selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    ret

section .data
align 4
gdtr:
    dw 0
    dd 0

section .bss
align 4
boot_magic:
    resd 1
boot_mbi:
    resd 1

align 16
resb 16384
stack_space:
