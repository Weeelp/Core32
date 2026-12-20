#include "command.h"

void command_ps(const char *args) {
    (void)args;
    command_cat("/proc/1/status", &(shell_t){{"/"}});
    command_cat("/proc/2/status", &(shell_t){{"/"}});
}
