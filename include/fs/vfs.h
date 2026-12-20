#ifndef FS_VFS_H
#define FS_VFS_H

#define VFS_MAX_NODES       64
#define VFS_MAX_FILES       32
#define VFS_PATH_MAX        64
#define VFS_NAME_MAX        32

#define VFS_O_READ          1
#define VFS_O_WRITE         2

#define VFS_TYPE_DIR       (1u << 0)
#define VFS_TYPE_FILE      (1u << 1)
#define VFS_TYPE_PROCESS   (1u << 2)
#define VFS_TYPE_DRIVER    (1u << 3)
#define VFS_TYPE_INFO      (1u << 4)

typedef int (*vfs_read_fn)(unsigned int context, void *buf,
                           unsigned int len, unsigned int offset);
typedef int (*vfs_write_fn)(unsigned int context, const void *buf, unsigned int len);

typedef struct {
    vfs_read_fn  read;
    vfs_write_fn write;
} vfs_ops_t;

typedef struct {
    unsigned int id;
    unsigned int type;
    unsigned int size;
} vfs_stat_t;

void vfs_init(void);
int  vfs_register(const char *path, const vfs_ops_t *ops);
int  vfs_mkdir(const char *path, unsigned int type);
int  vfs_register_file(const char *path, unsigned int type,
                       const void *data, unsigned int size);
int  vfs_register_info(const char *path, unsigned int type,
                       vfs_read_fn read, unsigned int context);
int  vfs_mount_boot(const char *name, const void *data, unsigned int size);
int  vfs_stat(const char *path, vfs_stat_t *stat);
int  vfs_list_text(const char *path, char *buf, unsigned int len);
int  vfs_list_tree_text(const char *path, char *buf, unsigned int len);

int  vfs_open(const char *path, unsigned int flags, unsigned int context,
              unsigned int owner);
int  vfs_read(int fd, void *buf, unsigned int len, unsigned int owner);
int  vfs_write(int fd, const void *buf, unsigned int len, unsigned int owner);
int  vfs_close(int fd, unsigned int owner);
void vfs_close_owner(unsigned int owner);

#endif
