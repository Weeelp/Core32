#include "command.h"

void command_ls(const char *args, const shell_t *shell) {
    char path[64];
    char output[512];
    const char *arg = command_skip_spaces(args);
    unsigned int recursive = 0;
    int len;

    if (arg[0] == '-' && (arg[1] == 'R' || arg[1] == 'r') &&
        (arg[2] == 0 || command_space(arg[2]))) {
        recursive = 1;
        arg = command_skip_spaces(arg + 2);
    }

    command_resolve(shell, arg, path);
    len = syscall4(SYS_GETDENTS, (int)path, (int)output,
                   sizeof(output) - 1, recursive);
    if (len < 0) {
        command_puts("ls: no such directory\n");
        return;
    }
    command_print(output, len);
}
