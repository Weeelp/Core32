#ifndef USER_COMMANDS_COMMAND_H
#define USER_COMMANDS_COMMAND_H

#define SYS_READ      3
#define SYS_WRITE     4
#define SYS_OPEN      5
#define SYS_CLOSE     6
#define SYS_STAT      106
#define SYS_GETPID    20
#define SYS_GETDENTS  141
#define SYS_SLEEP     162
#define SYS_CLEAR     202

#define VFS_O_READ    1
#define VFS_TYPE_DIR  1

struct vfs_stat {
    unsigned int id;
    unsigned int type;
    unsigned int size;
};

typedef struct {
    char cwd[64];
} shell_t;

static inline int syscall2(int num, int a, int b) {
    int ret;
    __asm__ __volatile__("int $0x80"
        : "=a"(ret) : "a"(num), "b"(a), "c"(b) : "memory");
    return ret;
}

static inline int syscall3(int num, int a, int b, int c) {
    int ret;
    __asm__ __volatile__("int $0x80"
        : "=a"(ret) : "a"(num), "b"(a), "c"(b), "d"(c) : "memory");
    return ret;
}

static inline int syscall4(int num, int a, int b, int c, int d) {
    int ret;
    __asm__ __volatile__("int $0x80"
        : "=a"(ret) : "a"(num), "b"(a), "c"(b), "d"(c), "S"(d) : "memory");
    return ret;
}

static inline void command_print(const char *s, int len) {
    syscall2(SYS_WRITE, (int)s, len);
}

static inline void command_puts(const char *s) {
    int len = 0;
    while (s[len]) len++;
    command_print(s, len);
}

static inline int command_same(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static inline int command_space(char c) {
    return c == ' ' || c == '\t';
}

static inline const char *command_skip_spaces(const char *s) {
    while (command_space(*s)) s++;
    return s;
}

static inline const char *command_after_word(const char *s) {
    while (*s && !command_space(*s)) s++;
    return command_skip_spaces(s);
}

void command_copy(char *dst, const char *src);
void command_resolve(const shell_t *shell, const char *arg, char *path);
void command_run(shell_t *shell, const char *line);
void shell_run(void);

void command_help(const char *args);
void command_ls(const char *args, const shell_t *shell);
void command_cd(const char *args, shell_t *shell);
void command_cat(const char *args, const shell_t *shell);
void command_clear(const char *args);
void command_clean(const char *args);
void command_echo(const char *args);
void command_pwd(const char *args, const shell_t *shell);
void command_ps(const char *args);

#endif
