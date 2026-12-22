#include "disk.h"
#include "../utils/string.h"

#define FS_DISK_BLOCK_SIZE 512u
#define FS_DISK_BLOCK_COUNT 64u

static uint8_t fs_disk_storage[FS_DISK_BLOCK_SIZE * FS_DISK_BLOCK_COUNT];

void fs_disk_init(void) {
    memset(fs_disk_storage, 0, sizeof(fs_disk_storage));
}

int fs_disk_read(uint32_t block, void *buffer, size_t size) {
    size_t offset = (size_t)block * FS_DISK_BLOCK_SIZE;
    if (!buffer) return 0;
    if (offset + size > sizeof(fs_disk_storage)) return 0;
    memcpy(buffer, fs_disk_storage + offset, size);
    return 1;
}

int fs_disk_write(uint32_t block, const void *buffer, size_t size) {
    size_t offset = (size_t)block * FS_DISK_BLOCK_SIZE;
    if (!buffer) return 0;
    if (offset + size > sizeof(fs_disk_storage)) return 0;
    memcpy(fs_disk_storage + offset, buffer, size);
    return 1;
}