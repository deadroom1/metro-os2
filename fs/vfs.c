#include "vfs.h"
#include "inode.h"
#include "initrd/initrd.h"
#include "fat32/fat32.h"
#include "../utils/log.h"
#include "../utils/string.h"

static int starts_with(const char *s, const char *prefix) {
    while (*prefix) {
        if (*s++ != *prefix++) return 0;
    }
    return 1;
}

static int streq(const char *a, const char *b) {
    return strcmp(a, b) == 0;
}

static const char *fat32_path_name(const char *path) {
    if (streq(path, "/fat") || streq(path, "/fat32")) return NULL;
    if (starts_with(path, "/fat/")) return path + 4; /* keep leading / */
    if (starts_with(path, "/fat32/")) return path + 6;
    return (const char *)0;
}

static int is_fat32_root(const char *path) {
    return streq(path, "/fat") || streq(path, "/fat32");
}

static const char *initrd_path_name(const char *path) {
    if (streq(path, "/initrd")) return NULL;
    if (starts_with(path, "/initrd/")) return path + 8;
    return NULL;
}

void vfs_init(void) {
    fs_init();
    initrd_init(NULL, 0);
    fat32_init();
    log_info("VFS subsystem initialized");
}

int vfs_create_file(const char *path, const char *content) {
    const char *p = fat32_path_name(path);
    if (is_fat32_root(path) || streq(path, "/initrd") || initrd_path_name(path)) return 0;
    if (p) {
        if (!fat32_create_file(p)) return 0;
        if (content && content[0]) return fat32_write_file(p, content, strlen(content));
        return 1;
    }
    return fs_create_file(path, content);
}

int vfs_create_dir(const char *path) {
    const char *p = fat32_path_name(path);
    if (is_fat32_root(path) || streq(path, "/initrd") || initrd_path_name(path)) return 0;
    if (p) return fat32_mkdir(p);
    return fs_create_dir(path);
}

int vfs_remove(const char *path) {
    const char *p = fat32_path_name(path);
    if (is_fat32_root(path) || streq(path, "/initrd") || initrd_path_name(path)) return 0;
    if (p) return fat32_remove(p);
    return fs_remove(path);
}

int vfs_read_file(const char *path, char *buffer, size_t buffer_size, size_t *out_size) {
    const char *name;
    name = fat32_path_name(path);
    if (name && name[0]) return fat32_read_file(name, buffer, buffer_size, out_size);
    name = initrd_path_name(path);
    if (name && name[0]) return initrd_read_file(name, buffer, buffer_size, out_size);
    return fs_read_file(path, buffer, buffer_size, out_size);
}

int vfs_write_file(const char *path, const char *buffer, size_t size) {
    const char *p = fat32_path_name(path);
    if (is_fat32_root(path) || streq(path, "/initrd") || initrd_path_name(path)) return 0;
    if (p) return fat32_write_file(p, buffer, size);
    return fs_write_file(path, buffer, size);
}

int vfs_list_dir(const char *path, char *buffer, size_t buffer_size) {
    const char *name;
    if (!buffer || buffer_size == 0) return 0;
    buffer[0] = 0;

    if (is_fat32_root(path)) {
        return fat32_list_dir("/", buffer, buffer_size);
    }
    name = fat32_path_name(path);
    if (name) return fat32_list_dir(name, buffer, buffer_size);

    if (streq(path, "/initrd")) return initrd_list_files(buffer, buffer_size);
    name = initrd_path_name(path);
    if (name) return -1;

    int n = fs_list_dir(path, buffer, buffer_size);
    if (n < 0) return n;

    if (streq(path, "/")) {
        size_t off = (size_t)n;
        const char *mounts[] = {"fat/", "initrd/"};
        for (int i = 0; i < 2; i++) {
            size_t len = strlen(mounts[i]);
            if (off + len + 1 >= buffer_size) break;
            memcpy(buffer + off, mounts[i], len);
            off += len;
            buffer[off++] = '\n';
            buffer[off] = 0;
        }
        return (int)off;
    }

    return n;
}

int vfs_is_dir(const char *path) {
    const char *p = fat32_path_name(path);
    if (is_fat32_root(path) || streq(path, "/initrd")) return 1;
    if (p) return fat32_is_dir(p);
    if (initrd_path_name(path)) return 0;
    return fs_is_dir(path);
}

int vfs_exists(const char *path) {
    const char *name;
    if (is_fat32_root(path) || streq(path, "/initrd")) return 1;
    name = fat32_path_name(path);
    if (name && name[0]) return fat32_exists(name);
    name = initrd_path_name(path);
    if (name && name[0]) {
        char tmp[64]; size_t sz = 0;
        return initrd_read_file(name, tmp, sizeof(tmp), &sz);
    }
    return fs_exists(path);
}