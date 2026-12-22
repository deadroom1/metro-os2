#include "inode.h"
#include "disk.h"
#include "../utils/string.h"

#define FS_MAX_ENTRIES 32u
#define FS_MAX_NAME_LEN 32u
#define FS_MAX_PATH_LEN 64u
#define FS_DATA_BLOCK_SIZE 512u
#define FS_MAX_DATA_BLOCKS 48u
#define FS_ROOT_BLOCK 0u
#define FS_DATA_BLOCK_BASE 4u

typedef struct {
    char name[FS_MAX_NAME_LEN]; /* full path */
    uint8_t type;
    uint32_t block;
    uint32_t size;
    uint8_t used;
} fs_entry_t;

typedef struct {
    uint32_t magic;
    uint32_t entry_count;
    uint8_t block_used[FS_MAX_DATA_BLOCKS];
    fs_entry_t entries[FS_MAX_ENTRIES];
} fs_root_t;

#define FS_MAGIC 0x4D455446u /* METF */

static fs_root_t root_state;

static size_t fs_strlen(const char *s) {
    return strlen(s);
}

static int fs_streq(const char *a, const char *b) {
    if (!a || !b) return 0;
    return strcmp(a, b) == 0;
}

static void fs_copy(char *dst, size_t dst_size, const char *src) {
    if (!dst || dst_size == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (src[i] && i + 1 < dst_size) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static int fs_normalize_path(const char *path, char *out, size_t out_size) {
    if (!path || !out || out_size < 2) return 0;
    if (path[0] != '/') return 0;

    /* simple normalization: collapse multiple slashes, remove trailing slash (except root) */
    size_t j = 0;
    int prev_slash = 0;
    for (size_t i = 0; path[i] && j + 1 < out_size; i++) {
        char c = path[i];
        if (c == '/') {
            if (prev_slash) continue;
            prev_slash = 1;
            out[j++] = c;
        } else {
            prev_slash = 0;
            out[j++] = c;
        }
    }
    if (j == 0) {
        out[0] = '/';
        out[1] = 0;
        return 1;
    }
    /* strip trailing slash unless root */
    if (j > 1 && out[j - 1] == '/') j--;
    out[j] = 0;
    return 1;
}

static int fs_find_index(const char *path) {
    for (uint32_t i = 0; i < FS_MAX_ENTRIES; i++) {
        if (root_state.entries[i].used && fs_streq(root_state.entries[i].name, path)) {
            return (int)i;
        }
    }
    return -1;
}

static int fs_find_entry(const char *path, fs_entry_t **out_entry) {
    int idx = fs_find_index(path);
    if (idx < 0) return 0;
    if (out_entry) *out_entry = &root_state.entries[idx];
    return 1;
}

static int fs_save_root(void) {
    root_state.magic = FS_MAGIC;
    return fs_disk_write(FS_ROOT_BLOCK, &root_state, sizeof(root_state));
}

static int fs_load_root(void) {
    fs_root_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    if (!fs_disk_read(FS_ROOT_BLOCK, &tmp, sizeof(tmp))) return 0;
    if (tmp.magic != FS_MAGIC) return 0;
    memcpy(&root_state, &tmp, sizeof(root_state));
    return 1;
}

static int fs_alloc_block(uint32_t *out_block) {
    for (uint32_t i = 0; i < FS_MAX_DATA_BLOCKS; i++) {
        if (!root_state.block_used[i]) {
            root_state.block_used[i] = 1;
            *out_block = FS_DATA_BLOCK_BASE + i;
            return 1;
        }
    }
    return 0;
}

static void fs_free_block(uint32_t block) {
    if (block < FS_DATA_BLOCK_BASE) return;
    uint32_t idx = block - FS_DATA_BLOCK_BASE;
    if (idx < FS_MAX_DATA_BLOCKS) root_state.block_used[idx] = 0;
}

static fs_entry_t *fs_alloc_entry(void) {
    for (uint32_t i = 0; i < FS_MAX_ENTRIES; i++) {
        if (!root_state.entries[i].used) return &root_state.entries[i];
    }
    return NULL;
}

static void fs_parent_path(const char *path, char *parent, size_t parent_size) {
    fs_copy(parent, parent_size, "/");
    if (!path || fs_streq(path, "/")) return;
    size_t len = fs_strlen(path);
    while (len > 1 && path[len - 1] == '/') len--;
    /* find last slash */
    size_t last = 0;
    for (size_t i = 0; i < len; i++) {
        if (path[i] == '/') last = i;
    }
    if (last == 0) {
        fs_copy(parent, parent_size, "/");
        return;
    }
    if (last >= parent_size) last = parent_size - 1;
    memcpy(parent, path, last);
    parent[last] = 0;
}

static const char *fs_basename(const char *path) {
    const char *last = path;
    for (const char *p = path; *p; p++) {
        if (*p == '/' && *(p + 1)) last = p + 1;
    }
    if (fs_streq(path, "/")) return "/";
    return last;
}

static int fs_parent_exists_or_root(const char *path) {
    char parent[FS_MAX_PATH_LEN];
    fs_parent_path(path, parent, sizeof(parent));
    if (fs_streq(parent, "/")) return 1;
    fs_entry_t *e = NULL;
    if (!fs_find_entry(parent, &e)) return 0;
    return e->type == FS_INODE_DIR;
}

static int fs_is_direct_child(const char *dir, const char *entry_path) {
    char parent[FS_MAX_PATH_LEN];
    fs_parent_path(entry_path, parent, sizeof(parent));
    return fs_streq(parent, dir);
}

void fs_init(void) {
    memset(&root_state, 0, sizeof(root_state));
    fs_disk_init();

    if (!fs_load_root()) {
        memset(&root_state, 0, sizeof(root_state));
        root_state.magic = FS_MAGIC;
        /* seed default structure */
        fs_create_dir("/");
        fs_create_dir("/boot");
        fs_create_dir("/etc");
        fs_create_dir("/home");
        fs_create_dir("/docs");
        fs_create_file("/docs/readme.txt", "METRO-OS RAMFS\nType help for commands.\n");
        fs_create_file("/etc/system.conf", "name=METRO-OS\nmode=live\n");
        fs_save_root();
    }
}

int fs_create_dir(const char *path) {
    char npath[FS_MAX_PATH_LEN];
    if (!fs_normalize_path(path, npath, sizeof(npath))) return 0;
    if (fs_exists(npath)) return 0;
    if (!fs_parent_exists_or_root(npath)) return 0;

    fs_entry_t *entry = fs_alloc_entry();
    if (!entry) return 0;
    memset(entry, 0, sizeof(*entry));
    fs_copy(entry->name, sizeof(entry->name), npath);
    entry->type = FS_INODE_DIR;
    entry->block = 0;
    entry->size = 0;
    entry->used = 1;
    root_state.entry_count++;
    return fs_save_root();
}

int fs_create_file(const char *path, const char *content) {
    char npath[FS_MAX_PATH_LEN];
    if (!path || !content) return 0;
    if (!fs_normalize_path(path, npath, sizeof(npath))) return 0;
    if (fs_streq(npath, "/")) return 0;
    if (fs_exists(npath)) return 0;
    if (!fs_parent_exists_or_root(npath)) return 0;

    fs_entry_t *entry = fs_alloc_entry();
    if (!entry) return 0;
    uint32_t block = 0;
    if (!fs_alloc_block(&block)) return 0;

    memset(entry, 0, sizeof(*entry));
    fs_copy(entry->name, sizeof(entry->name), npath);
    entry->type = FS_INODE_FILE;
    entry->block = block;
    entry->size = strlen(content);
    if (entry->size > FS_DATA_BLOCK_SIZE) entry->size = FS_DATA_BLOCK_SIZE;
    entry->used = 1;
    root_state.entry_count++;

    if (entry->size > 0) {
        if (!fs_disk_write(entry->block, content, entry->size)) {
            entry->used = 0;
            root_state.entry_count--;
            fs_free_block(block);
            return 0;
        }
    }
    return fs_save_root();
}

int fs_remove(const char *path) {
    char npath[FS_MAX_PATH_LEN];
    if (!fs_normalize_path(path, npath, sizeof(npath))) return 0;
    if (fs_streq(npath, "/")) return 0;

    int idx = fs_find_index(npath);
    if (idx < 0) return 0;
    fs_entry_t *entry = &root_state.entries[idx];

    if (entry->type == FS_INODE_DIR) {
        /* refuse to remove non-empty dir */
        for (uint32_t i = 0; i < FS_MAX_ENTRIES; i++) {
            if (root_state.entries[i].used && fs_is_direct_child(npath, root_state.entries[i].name)) {
                return 0;
            }
        }
    }

    if (entry->type == FS_INODE_FILE) {
        fs_free_block(entry->block);
    }

    memset(entry, 0, sizeof(*entry));
    if (root_state.entry_count > 0) root_state.entry_count--;
    return fs_save_root();
}

int fs_read_file(const char *path, char *buffer, size_t buffer_size, size_t *out_size) {
    char npath[FS_MAX_PATH_LEN];
    fs_entry_t *entry = NULL;
    if (!fs_normalize_path(path, npath, sizeof(npath))) return 0;
    if (!buffer || buffer_size == 0 || !fs_find_entry(npath, &entry)) return 0;
    if (entry->type != FS_INODE_FILE) return 0;

    size_t size = entry->size;
    if (size >= buffer_size) size = buffer_size - 1;
    if (size > 0) {
        if (!fs_disk_read(entry->block, buffer, size)) return 0;
    }
    buffer[size] = 0;
    if (out_size) *out_size = size;
    return 1;
}

int fs_write_file(const char *path, const char *buffer, size_t size) {
    char npath[FS_MAX_PATH_LEN];
    fs_entry_t *entry = NULL;
    if (!fs_normalize_path(path, npath, sizeof(npath))) return 0;
    if (!buffer || !fs_find_entry(npath, &entry)) return 0;
    if (entry->type != FS_INODE_FILE) return 0;

    if (size > FS_DATA_BLOCK_SIZE) size = FS_DATA_BLOCK_SIZE;
    entry->size = size;
    if (size > 0) {
        if (!fs_disk_write(entry->block, buffer, size)) return 0;
    }
    return fs_save_root();
}

int fs_list_dir(const char *path, char *buffer, size_t buffer_size) {
    char npath[FS_MAX_PATH_LEN];
    if (!buffer || buffer_size == 0) return 0;
    buffer[0] = 0;
    if (!fs_normalize_path(path ? path : "/", npath, sizeof(npath))) return 0;

    fs_entry_t *dir = NULL;
    if (!fs_streq(npath, "/")) {
        if (!fs_find_entry(npath, &dir) || dir->type != FS_INODE_DIR) return -1;
    }

    size_t offset = 0;
    for (uint32_t i = 0; i < FS_MAX_ENTRIES; i++) {
        fs_entry_t *e = &root_state.entries[i];
        if (!e->used) continue;
        if (fs_streq(e->name, "/")) continue;
        if (!fs_is_direct_child(npath, e->name)) continue;

        const char *name = fs_basename(e->name);
        size_t len = strlen(name);
        int is_dir = (e->type == FS_INODE_DIR);
        size_t extra = is_dir ? 2 : 0; /* "/" + "\n" */
        if (offset + len + extra + 1 >= buffer_size) break;

        memcpy(buffer + offset, name, len);
        offset += len;
        if (is_dir) buffer[offset++] = '/';
        buffer[offset++] = '\n';
        buffer[offset] = 0;
    }
    return (int)offset;
}

int fs_is_dir(const char *path) {
    char npath[FS_MAX_PATH_LEN];
    fs_entry_t *entry = NULL;
    if (!fs_normalize_path(path, npath, sizeof(npath))) return 0;
    if (!fs_find_entry(npath, &entry)) return 0;
    return entry->type == FS_INODE_DIR;
}

int fs_exists(const char *path) {
    char npath[FS_MAX_PATH_LEN];
    fs_entry_t *entry = NULL;
    if (!fs_normalize_path(path, npath, sizeof(npath))) return 0;
    return fs_find_entry(npath, &entry);
}