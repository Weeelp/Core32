#include "command.h"

void command_cat(const char *args, const shell_t *shell) {
    char path[64];
    char buffer[64];
    int fd;
    int len;

    command_resolve(shell, args, path);
    if (!path[0] || command_same(path, "/")) {
        command_puts("cat: missing file\n");
        return;
    }

    fd = syscall2(SYS_OPEN, (int)path, VFS_O_READ);
    if (fd < 0) {
        command_puts("cat: file not found\n");
        return;
    }
    while ((len = syscall3(SYS_READ, fd, (int)buffer, sizeof(buffer))) > 0)
        command_print(buffer, len);
    syscall2(SYS_CLOSE, fd, 0);
}
