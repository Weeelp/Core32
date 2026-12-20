#include "command.h"

void command_copy(char *dst, const char *src) {
    unsigned int i = 0;
    while (src[i] && i + 1 < 64) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static void trim_slash(char *path) {
    unsigned int len = 0;
    while (path[len]) len++;
    while (len > 1 && path[len - 1] == '/')
        path[--len] = 0;
}

void command_resolve(const shell_t *shell, const char *arg, char *path) {
    const char *part = command_skip_spaces(arg ? arg : "");
    unsigned int used = 0;

    if (!part[0] || command_same(part, ".")) {
        command_copy(path, shell->cwd);
        return;
    }
    if (part[0] == '/') {
        command_copy(path, part);
        trim_slash(path);
        return;
    }

    if (command_same(shell->cwd, "/")) {
        path[used++] = '/';
    } else {
        command_copy(path, shell->cwd);
        while (path[used]) used++;
        if (used + 1 < 64) path[used++] = '/';
    }
    for (unsigned int i = 0; part[i] && used + 1 < 64; i++)
        path[used++] = part[i];
    path[used] = 0;
    trim_slash(path);
}

void command_run(shell_t *shell, const char *line) {
    if (command_same(line, "help")) {
        command_help(line);
    } else if (command_same(line, "clear")) {
        command_clear(line);
    } else if (command_same(line, "clean")) {
        command_clean(line);
    } else if (command_same(line, "pwd")) {
        command_pwd(line, shell);
    } else if (command_same(line, "ps")) {
        command_ps(line);
    } else if (line[0] == 'l' && line[1] == 's' &&
               (line[2] == 0 || command_space(line[2]))) {
        command_ls(command_after_word(line), shell);
    } else if (line[0] == 'c' && line[1] == 'd' &&
               (line[2] == 0 || command_space(line[2]))) {
        command_cd(command_after_word(line), shell);
    } else if (line[0] == 'c' && line[1] == 'a' && line[2] == 't' &&
               (line[3] == 0 || command_space(line[3]))) {
        command_cat(command_after_word(line), shell);
    } else if (line[0] == 'e' && line[1] == 'c' && line[2] == 'h' &&
               line[3] == 'o' && (line[4] == 0 || command_space(line[4]))) {
        command_echo(command_after_word(line));
    } else if (line[0]) {
        command_puts("unknown command\n");
    }
}

void shell_run(void) {
    shell_t shell = {{"/"}};
    char line[64];
    unsigned int used = 0;
    char c;

    command_puts("mini-shell\n$ ");
    for (;;) {
        if (syscall3(SYS_READ, 0, (int)&c, 1) <= 0) continue;
        if (c == '\n') {
            line[used] = 0;
            command_run(&shell, line);
            used = 0;
            command_puts("$ ");
        } else if (used + 1 < sizeof(line)) {
            line[used++] = c;
        }
    }
}
