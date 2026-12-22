#ifndef VFS_H
#define VFS_H

#include "../lib/types.h"

void vfs_init(void);
int vfs_create_file(const char *path, const char *content);
int vfs_create_dir(const char *path);
int vfs_remove(const char *path);
int vfs_read_file(const char *path, char *buffer, size_t buffer_size, size_t *out_size);
int vfs_write_file(const char *path, const char *buffer, size_t size);
int vfs_list_dir(const char *path, char *buffer, size_t buffer_size);
int vfs_is_dir(const char *path);
int vfs_exists(const char *path);

#endif
