#include "command.h"

void command_pwd(const char *args, const shell_t *shell) {
    (void)args;
    command_puts(shell->cwd);
    command_puts("\n");
}
