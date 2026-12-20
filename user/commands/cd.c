#include "command.h"

void command_cd(const char *args, shell_t *shell) {
    char path[64];
    struct vfs_stat stat;
    const char *arg = command_skip_spaces(args);

    if (!arg[0] || command_same(arg, ".")) return;
    if (command_same(arg, "..")) {
        unsigned int len = 0;
        while (shell->cwd[len]) len++;
        if (len > 1) {
            len--;
            while (len && shell->cwd[len] != '/') len--;
            if (!len) len = 1;
            shell->cwd[len] = 0;
        }
        return;
    }

    command_resolve(shell, arg, path);
    if (syscall2(SYS_STAT, (int)path, (int)&stat) < 0 ||
        !(stat.type & VFS_TYPE_DIR)) {
        command_puts("cd: no such directory\n");
        return;
    }
    command_copy(shell->cwd, path);
}
