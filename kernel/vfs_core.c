#include <stdint.h>
#include <stddef.h>
#include "../include/vfs.h"
#include "../include/mm.h"

#define MAX_VNODES    32
#define MAX_FDS       32
#define VFS_PATH_MAX  128

typedef struct {
    vnode_t *vn;
    size_t   offset;
    int      flags;
    int      open;
} fd_entry_t;

static vnode_t vnodes[MAX_VNODES];
static fd_entry_t fd_table[MAX_FDS];

static int str_eq(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *b) {
        if (*a != *b) return 0;
        a++;
        b++;
    }
    return *a == *b;
}

static void normalize_path(const char *in, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    out[0] = '\0';
    if (!in || in[0] != '/') return;

    size_t out_pos = 1;
    out[0] = '/';
    out[1] = '\0';

    const char *p = in;
    while (*p != '\0') {
        while (*p == '/') p++;
        if (*p == '\0') break;

        const char *seg_start = p;
        while (*p != '\0' && *p != '/') p++;
        size_t seg_len = (size_t)(p - seg_start);

        if (seg_len == 1 && seg_start[0] == '.') {
            continue;
        }
        if (seg_len == 2 && seg_start[0] == '.' && seg_start[1] == '.') {
            if (out_pos > 1) {
                out_pos--;
                while (out_pos > 1 && out[out_pos - 1] != '/') {
                    out_pos--;
                }
                if (out_pos > 1 && out[out_pos - 1] == '/') {
                    out_pos--;
                }
                out[out_pos] = '\0';
            }
            continue;
        }

        if (out_pos > 1) {
            if (out_pos + 1 >= out_sz) return;
            out[out_pos++] = '/';
        }
        if (out_pos + seg_len >= out_sz) return;
        for (size_t i = 0; i < seg_len; i++) {
            out[out_pos++] = seg_start[i];
        }
        out[out_pos] = '\0';
    }
}

int vfs_register_node(const char *path, const vnode_ops_t *ops, void *priv) {
    if (!path || !ops) return -1;
    char norm[VFS_PATH_MAX];
    normalize_path(path, norm, sizeof(norm));
    if (norm[0] == '\0') return -1;

    for (int i = 0; i < MAX_VNODES; i++) {
        if (vnodes[i].in_use && str_eq(vnodes[i].path, norm)) {
            return -1;
        }
    }
    for (int i = 0; i < MAX_VNODES; i++) {
        if (!vnodes[i].in_use) {
            vnodes[i].path = path;
            vnodes[i].ops = ops;
            vnodes[i].private_data = priv;
            vnodes[i].in_use = 1;
            return 0;
        }
    }
    return -1;
}

vnode_t *vfs_resolve(const char *path) {
    char norm[VFS_PATH_MAX];
    normalize_path(path, norm, sizeof(norm));
    if (norm[0] == '\0') return NULL;

    for (int i = 0; i < MAX_VNODES; i++) {
        if (vnodes[i].in_use) {
            char vnorm[VFS_PATH_MAX];
            normalize_path(vnodes[i].path, vnorm, sizeof(vnorm));
            if (vnorm[0] != '\0' && str_eq(vnorm, norm)) {
                return &vnodes[i];
            }
        }
    }
    return NULL;
}

int fd_open(const char *path, int flags) {
    vnode_t *vn = vfs_resolve(path);
    if (!vn) return -2;
    for (int fd = 3; fd < MAX_FDS; fd++) {
        if (!fd_table[fd].open) {
            fd_table[fd].vn = vn;
            fd_table[fd].offset = 0;
            fd_table[fd].flags = flags;
            fd_table[fd].open = 1;
            return fd;
        }
    }
    return -24;
}

long fd_read(int fd, void *ubuf, size_t len) {
    if (fd < 0 || fd >= MAX_FDS || !fd_table[fd].open) return -9;
    vnode_t *vn = fd_table[fd].vn;
    if (!vn || !vn->ops || !vn->ops->read) return -22;
    if (!user_range_valid((uintptr_t)ubuf, len)) return -14;

    uint8_t kbuf[256];
    size_t total = 0;
    uint8_t *dst = (uint8_t *)ubuf;
    while (total < len) {
        size_t chunk = len - total;
        if (chunk > sizeof(kbuf)) chunk = sizeof(kbuf);
        ssize_t n = vn->ops->read(vn, kbuf, chunk, fd_table[fd].offset);
        if (n <= 0) {
            if (total == 0) return n;
            break;
        }
        if (copy_to_user(dst + total, kbuf, (size_t)n) != 0) return -14;
        fd_table[fd].offset += (size_t)n;
        total += (size_t)n;
        if ((size_t)n < chunk) break;
    }
    return (long)total;
}

long fd_write(int fd, const void *ubuf, size_t len) {
    if (fd < 0 || fd >= MAX_FDS || !fd_table[fd].open) return -9;
    vnode_t *vn = fd_table[fd].vn;
    if (!vn || !vn->ops || !vn->ops->write) return -22;
    if (!user_range_valid((uintptr_t)ubuf, len)) return -14;

    uint8_t kbuf[256];
    size_t total = 0;
    const uint8_t *src = (const uint8_t *)ubuf;
    while (total < len) {
        size_t chunk = len - total;
        if (chunk > sizeof(kbuf)) chunk = sizeof(kbuf);
        if (copy_from_user(kbuf, src + total, chunk) != 0) return -14;
        ssize_t n = vn->ops->write(vn, kbuf, chunk, fd_table[fd].offset);
        if (n <= 0) {
            if (total == 0) return n;
            break;
        }
        fd_table[fd].offset += (size_t)n;
        total += (size_t)n;
    }
    return (long)total;
}

long fd_ioctl(int fd, unsigned long req, unsigned long arg) {
    if (fd < 0 || fd >= MAX_FDS || !fd_table[fd].open) return -9;
    vnode_t *vn = fd_table[fd].vn;
    if (!vn || !vn->ops || !vn->ops->ioctl) return -25;
    return vn->ops->ioctl(vn, req, arg);
}

int fd_close(int fd) {
    if (fd < 0 || fd >= MAX_FDS || !fd_table[fd].open) return -9;
    vnode_t *vn = fd_table[fd].vn;
    int rc = (vn && vn->ops && vn->ops->close) ? vn->ops->close(vn) : 0;
    fd_table[fd].open = 0;
    fd_table[fd].vn = NULL;
    return rc;
}
