bits 32

extern kmain, exception_handler_c
global _start, set_gdt, load_idt, default_exception_handler
global exc_stub_pointers
global load_tss, syscall_stub
global load_cr3, enable_paging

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
    push ebx
    push eax
    call kmain
    add esp, 8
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
    push dword 0
    push dword 0xFF
    jmp exception_common

%macro EXC_STUB 1
exc_stub_%1:
    cli
%if %1 = 8 || %1 = 10 || %1 = 11 || %1 = 12 || %1 = 13 || %1 = 14 || %1 = 17
%else
    push dword 0
%endif
    push dword %1
    jmp exception_common
%endmacro

%assign i 0
%rep 32
    EXC_STUB i
%assign i i+1
%endrep

exception_common:
    pusha
    mov eax, esp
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

load_tss:
    mov ax, [esp+4]
    ltr ax
    ret

syscall_stub:
    cli
    push dword 0
    push dword 0x80
    jmp exception_common

enable_paging:
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax
    ret

load_data_segments:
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

section .data
align 4
exc_stub_pointers:
%macro EXC_PTR 1
    dd exc_stub_%1
%endmacro
%assign i 0
%rep 32
    EXC_PTR i
%assign i i+1
%endrep

section .bss
alignb 16
resb 16384
stack_space:
