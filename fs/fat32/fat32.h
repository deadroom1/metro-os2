#ifndef FAT32_H
#define FAT32_H

#include "../../lib/types.h"

int fat32_init(void);
int fat32_mount(void);
int fat32_is_ready(void);
int fat32_list_dir(const char *path, char *buffer, size_t buffer_size);
int fat32_read_file(const char *path, char *buffer, size_t buffer_size, size_t *out_size);
int fat32_write_file(const char *path, const char *buffer, size_t size);
int fat32_create_file(const char *path);
int fat32_mkdir(const char *path);
int fat32_remove(const char *path);
int fat32_is_dir(const char *path);
int fat32_exists(const char *path);
int fat32_format(void);
uint32_t fat32_total_sectors(void);
uint32_t fat32_free_clusters(void);

#endif