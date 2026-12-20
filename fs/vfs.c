#include "fs/vfs.h"
#include "tty/tty.h"

struct vfs_node {
    char path[VFS_PATH_MAX];
    unsigned int id;
    unsigned int type;
    unsigned int size;
    const unsigned char *data;
    vfs_ops_t ops;
    unsigned int context;
    unsigned char use_node_context;
};

struct vfs_file {
    unsigned int node;
    unsigned int flags;
    unsigned int context;
    unsigned int offset;
    unsigned int owner;
    unsigned char used;
};

static struct vfs_node nodes[VFS_MAX_NODES];
static struct vfs_file files[VFS_MAX_FILES];
static unsigned int node_count;
static unsigned int next_id;

static int same_path(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void copy_text(char *dst, const char *src, unsigned int max) {
    unsigned int i = 0;
    if (!max) return;
    while (src[i] && i + 1 < max) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static int add_node(const char *path, unsigned int type,
                    const void *data, unsigned int size,
                    const vfs_ops_t *ops, unsigned int context,
                    unsigned char use_node_context) {
    if (!path || !path[0] || node_count >= VFS_MAX_NODES) return -1;

    for (unsigned int i = 0; i < node_count; i++)
        if (same_path(nodes[i].path, path)) return -1;

    copy_text(nodes[node_count].path, path, VFS_PATH_MAX);
    nodes[node_count].id = next_id++;
    nodes[node_count].type = type;
    nodes[node_count].size = size;
    nodes[node_count].data = (const unsigned char *)data;
    nodes[node_count].context = context;
    nodes[node_count].use_node_context = use_node_context;
    nodes[node_count].ops.read = 0;
    nodes[node_count].ops.write = 0;
    if (ops) nodes[node_count].ops = *ops;
    node_count++;
    return 0;
}

static int find_node(const char *path) {
    if (!path) return -1;
    for (unsigned int i = 0; i < node_count; i++)
        if (same_path(nodes[i].path, path)) return (int)i;
    return -1;
}

static int tty_read(unsigned int context, void *buf, unsigned int len,
                    unsigned int offset) {
    (void)offset;
    return tty_read_to(context, buf, len);
}

static int tty_write(unsigned int context, const void *buf, unsigned int len) {
    const char *src = (const char *)buf;
    unsigned int i;

    if (context >= TTY_COUNT) return -1;

    for (i = 0; i < len; i++) {
        if (!src[i]) break;
        if (src[i] == '\n') tty_newline_to(context);
        else tty_put_char_to(context, src[i]);
    }
    return i;
}

static const vfs_ops_t tty_ops = {
    tty_read,
    tty_write
};

void vfs_init(void) {
    node_count = 0;
    next_id = 1;

    for (unsigned int i = 0; i < VFS_MAX_FILES; i++) {
        files[i].node = 0;
        files[i].flags = 0;
        files[i].context = 0;
        files[i].offset = 0;
        files[i].owner = 0;
        files[i].used = 0;
    }

    vfs_mkdir("/", VFS_TYPE_DIR);
    vfs_mkdir("/boot", VFS_TYPE_DIR);
    vfs_mkdir("/dev", VFS_TYPE_DIR);
    vfs_mkdir("/proc", VFS_TYPE_DIR | VFS_TYPE_PROCESS);
    vfs_register("/dev/tty", &tty_ops);
}

int vfs_register(const char *path, const vfs_ops_t *ops) {
    return add_node(path, VFS_TYPE_FILE | VFS_TYPE_DRIVER, 0, 0, ops, 0, 0);
}

int vfs_mkdir(const char *path, unsigned int type) {
    return add_node(path, VFS_TYPE_DIR | type, 0, 0, 0, 0, 0);
}

int vfs_register_file(const char *path, unsigned int type,
                     const void *data, unsigned int size) {
    return add_node(path, VFS_TYPE_FILE | type, data, size, 0, 0, 0);
}

int vfs_register_info(const char *path, unsigned int type,
                     vfs_read_fn read, unsigned int context) {
    vfs_ops_t ops = {read, 0};
    return add_node(path, VFS_TYPE_FILE | VFS_TYPE_INFO | type,
                    0, 0, &ops, context, 1);
}

int vfs_mount_boot(const char *name, const void *data, unsigned int size) {
    char path[VFS_PATH_MAX];
    unsigned int i = 0;

    path[0] = '/';
    path[1] = 'b'; path[2] = 'o'; path[3] = 'o'; path[4] = 't'; path[5] = '/';
    while (name && name[i] && i + 6 < VFS_PATH_MAX - 1) {
        path[i + 6] = name[i];
        i++;
    }
    path[i + 6] = 0;
    return vfs_register_file(path, VFS_TYPE_FILE, data, size);
}

int vfs_stat(const char *path, vfs_stat_t *stat) {
    int index = find_node(path);
    if (index < 0 || !stat) return -1;

    stat->id = nodes[index].id;
    stat->type = nodes[index].type;
    stat->size = nodes[index].size;
    return 0;
}

static const char *type_name(unsigned int type) {
    if (type & VFS_TYPE_DIR) return "dir";
    if (type & VFS_TYPE_DRIVER) return "driver";
    if (type & VFS_TYPE_INFO) return "info";
    if (type & VFS_TYPE_PROCESS) return "process";
    return "file";
}

static int child_name(const char *parent, const char *path,
                      char *name, unsigned int max);

static unsigned int append_text(char *buf, unsigned int used,
                                unsigned int len, const char *text) {
    while (*text && used + 1 < len)
        buf[used++] = *text++;
    return used;
}

static unsigned int append_node_text(const struct vfs_node *node,
                                     char *buf, unsigned int used,
                                     unsigned int len, const char *name) {
    char digits[11];
    unsigned int value = node->id;
    unsigned int count = 0;

    do {
        if (count == sizeof(digits)) break;
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value);

    for (int i = (int)count - 1; i >= 0 && used + 1 < len; i--)
        buf[used++] = digits[i];
    if (used + 1 < len) buf[used++] = ' ';
    used = append_text(buf, used, len, type_name(node->type));
    if (used + 1 < len) buf[used++] = ' ';
    used = append_text(buf, used, len, name);
    if (used + 1 < len) buf[used++] = '\n';
    return used;
}

static unsigned int append_children(const char *path, char *buf,
                                    unsigned int used, unsigned int len) {
    char name[VFS_NAME_MAX];

    for (unsigned int i = 0; i < node_count && used + 1 < len; i++) {
        if (child_name(path, nodes[i].path, name, sizeof(name)))
            used = append_node_text(&nodes[i], buf, used, len, name);
    }
    return used;
}

static int child_name(const char *parent, const char *path,
                     char *name, unsigned int max) {
    const char *rest;
    unsigned int i = 0;

    if (same_path(parent, "/")) {
        if (path[0] != '/') return 0;
        rest = path + 1;
    } else {
        unsigned int parent_len = 0;
        while (parent[parent_len]) parent_len++;
        for (unsigned int j = 0; j < parent_len; j++)
            if (parent[j] != path[j]) return 0;
        if (path[parent_len] != '/') return 0;
        rest = path + parent_len + 1;
    }

    if (!rest[0]) return 0;
    while (rest[i] && rest[i] != '/') i++;
    if (rest[i]) return 0;
    if (!max) return 0;
    for (unsigned int j = 0; j < i && j + 1 < max; j++) name[j] = rest[j];
    name[i < max ? i : max - 1] = 0;
    return 1;
}

int vfs_list_text(const char *path, char *buf, unsigned int len) {
    if (!buf || !len || find_node(path) < 0) return -1;
    buf[0] = 0;
    return (int)append_children(path, buf, 0, len);
}

static unsigned int append_tree(const char *path, char *buf,
                                unsigned int used, unsigned int len) {
    if (used + 1 >= len) return used;
    used = append_text(buf, used, len, path);
    if (used + 1 < len) buf[used++] = ':';
    if (used + 1 < len) buf[used++] = '\n';
    used = append_children(path, buf, used, len);

    for (unsigned int i = 0; i < node_count && used + 1 < len; i++) {
        if ((nodes[i].type & VFS_TYPE_DIR) &&
            child_name(path, nodes[i].path, (char[1]){0}, 1))
            used = append_tree(nodes[i].path, buf, used, len);
    }
    return used;
}

int vfs_list_tree_text(const char *path, char *buf, unsigned int len) {
    int node = find_node(path);
    if (!buf || !len || node < 0 || !(nodes[node].type & VFS_TYPE_DIR)) return -1;
    buf[0] = 0;
    return (int)append_tree(path, buf, 0, len);
}

int vfs_open(const char *path, unsigned int flags, unsigned int context,
             unsigned int owner) {
    int node = find_node(path);
    int fd = -1;
    if (node < 0 || !(flags & (VFS_O_READ | VFS_O_WRITE))) return -1;
    if ((nodes[node].type & VFS_TYPE_DIR) && (flags & VFS_O_WRITE)) return -1;

    for (unsigned int i = 0; i < VFS_MAX_FILES; i++) {
        if (!files[i].used) {
            fd = (int)i;
            break;
        }
    }
    if (fd < 0) return -1;

    files[fd].node = (unsigned int)node;
    files[fd].flags = flags;
    files[fd].context = nodes[node].use_node_context ? nodes[node].context : context;
    files[fd].offset = 0;
    files[fd].owner = owner;
    files[fd].used = 1;
    return fd;
}

int vfs_read(int fd, void *buf, unsigned int len, unsigned int owner) {
    struct vfs_file *file;
    struct vfs_node *node;
    unsigned int available;

    if (fd < 0 || fd >= VFS_MAX_FILES || !files[fd].used ||
        files[fd].owner != owner || !(files[fd].flags & VFS_O_READ) || !buf)
        return -1;
    file = &files[fd];
    node = &nodes[file->node];
    if (node->ops.read) {
        int result = node->ops.read(file->context, buf, len, file->offset);
        if (result > 0) file->offset += (unsigned int)result;
        return result;
    }
    if (!node->data || file->offset >= node->size) return 0;

    available = node->size - file->offset;
    if (len > available) len = available;
    for (unsigned int i = 0; i < len; i++)
        ((unsigned char *)buf)[i] = node->data[file->offset + i];
    file->offset += len;
    return (int)len;
}

int vfs_write(int fd, const void *buf, unsigned int len,
              unsigned int owner) {
    struct vfs_file *file;
    struct vfs_node *node;

    if (fd < 0 || fd >= VFS_MAX_FILES || !files[fd].used ||
        files[fd].owner != owner || !(files[fd].flags & VFS_O_WRITE) || !buf)
        return -1;
    file = &files[fd];
    node = &nodes[file->node];
    if (!node->ops.write) return -1;
    return node->ops.write(file->context, buf, len);
}

int vfs_close(int fd, unsigned int owner) {
    if (fd < 0 || fd >= VFS_MAX_FILES || !files[fd].used ||
        files[fd].owner != owner) return -1;
    files[fd].node = 0;
    files[fd].flags = 0;
    files[fd].context = 0;
    files[fd].offset = 0;
    files[fd].owner = 0;
    files[fd].used = 0;
    return 0;
}

void vfs_close_owner(unsigned int owner) {
    for (unsigned int i = 0; i < VFS_MAX_FILES; i++)
        if (files[i].used && files[i].owner == owner)
            vfs_close((int)i, owner);
}
