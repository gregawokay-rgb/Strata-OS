#ifndef STRATA_VFS_H
#define STRATA_VFS_H

#include <stdint.h>
#include <stddef.h>

typedef long ssize_t;

typedef struct vnode vnode_t;

typedef struct vnode_ops {
    ssize_t (*read)(vnode_t *vn, void *buf, size_t len, size_t offset);
    ssize_t (*write)(vnode_t *vn, const void *buf, size_t len, size_t offset);
    int     (*ioctl)(vnode_t *vn, unsigned long req, uintptr_t arg);
    int     (*close)(vnode_t *vn);
} vnode_ops_t;

struct vnode {
    const char        *path;
    const vnode_ops_t *ops;
    void              *private_data;
    int                in_use;
};

int      vfs_register_node(const char *path, const vnode_ops_t *ops, void *priv);
vnode_t *vfs_resolve(const char *path);

int      fd_open(const char *path, int flags);
long     fd_read(int fd, void *ubuf, size_t len);
long     fd_write(int fd, const void *ubuf, size_t len);
int      fd_close(int fd);

#endif
