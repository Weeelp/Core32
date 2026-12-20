
__asm__(
    ".globl _start\n"
    "_start:\n"
    "    mov $0x23, %ax\n"
    "    mov %ax, %ds\n"
    "    mov %ax, %es\n"
    "    mov %ax, %fs\n"
    "    mov %ax, %gs\n"
    "    call main3\n"
    "1:  jmp 1b\n"
);

#include "commands/command.h"

void main3(void) {
    char pid_msg[] = "pid: ?\n";
    int pid;

    pid = syscall2(SYS_GETPID, 0, 0);
    pid_msg[5] = '0' + pid;
    command_print(pid_msg, 7);

    if (pid == 1) {
        shell_run();
    } else {
        command_puts("service ready\n");
        for (;;) syscall2(SYS_SLEEP, 100, 0);
    }
}
