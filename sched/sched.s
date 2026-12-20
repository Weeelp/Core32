bits 32

global irq_common_stub, thread_trampoline
global irq_stub_pointers
extern irq_handler_c, schedule, sched_current_ptr

TCB_ESP   equ 0
TCB_ENTRY equ 4

section .text

%macro IRQ_STUB 1
irq_stub_%1:
    push dword %1 + 0x20
    jmp irq_common_stub
%endmacro

%assign i 0
%rep 16
    IRQ_STUB i
%assign i i+1
%endrep

irq_common_stub:
    pusha
    mov eax, [esp + 32]
    push eax
    call irq_handler_c
    add esp, 4
    mov eax, [sched_current_ptr]
    mov [eax + TCB_ESP], esp
    call schedule
    mov eax, [sched_current_ptr]
    mov esp, [eax + TCB_ESP]
    popa
    add esp, 4
    iretd

thread_trampoline:
    mov eax, [sched_current_ptr]
    call [eax + TCB_ENTRY]
.spin:
    jmp .spin

section .data
align 4
irq_stub_pointers:
%macro IRQ_STUB_PTR 1
    dd irq_stub_%1
%endmacro
%assign i 0
%rep 16
    IRQ_STUB_PTR i
%assign i i+1
%endrep
