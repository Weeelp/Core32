#include "command.h"

void command_clear(const char *args) {
    (void)args;
    syscall2(SYS_CLEAR, 0, 0);
}
