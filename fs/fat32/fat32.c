#include "fat32.h"
#include "../../drivers/ata.h"
#include "../../utils/string.h"
#include "../../utils/log.h"

#pragma pack(push,1)
typedef struct {
    uint8_t  jmp[3];
    char     oem[8];
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  fat_count;
    uint16_t root_entry_count;
    uint16_t total_sectors16;
    uint8_t  media;
    uint16_t fat_size16;
    uint16_t sectors_per_track;
    uint16_t head_count;
    uint32_t hidden_sectors;
    uint32_t total_sectors32;
    uint32_t fat_size32;
    uint16_t ext_flags;
    uint16_t fs_version;
    uint32_t root_cluster;
    uint16_t fs_info;
    uint16_t backup_boot;
    uint8_t  reserved[12];
    uint8_t  drive_number;
    uint8_t  reserved1;
    uint8_t  boot_sig;
    uint32_t volume_id;
    char     volume_label[11];
    char     fs_type[8];
} fat32_bpb_t;

typedef struct {
    char name[11];
    uint8_t attr;
    uint8_t ntres;
    uint8_t crt_time_tenth;
    uint16_t crt_time;
    uint16_t crt_date;
    uint16_t last_acc_date;
    uint16_t fst_clus_hi;
    uint16_t wrt_time;
    uint16_t wrt_date;
    uint16_t fst_clus_lo;
    uint32_t file_size;
} fat_dirent_t;
#pragma pack(pop)

#define ATTR_READ_ONLY 0x01
#define ATTR_HIDDEN    0x02
#define ATTR_SYSTEM    0x04
#define ATTR_VOLUME_ID 0x08
#define ATTR_DIRECTORY 0x10
#define ATTR_LFN       0x0F

static fat32_bpb_t bpb;
static uint32_t fat_begin_lba;
static uint32_t cluster_begin_lba;
static uint32_t bytes_per_sector;
static uint32_t sectors_per_cluster;
static uint32_t root_dir_cluster;
static uint32_t total_clusters;
static int ready = 0;
static uint8_t sector_buf[512];
static uint8_t cluster_buf[8192];
static uint32_t fat_cache_sector = 0xFFFFFFFF;
static uint8_t fat_sector_buf[512];

static int streq(const char *a, const char *b) { return strcmp(a,b)==0; }

static int read_sector(uint32_t lba, void *buf) { return ata_read28(lba, 1, buf); }
static int write_sector(uint32_t lba, const void *buf) { return ata_write28(lba, 1, buf); }

static uint32_t cluster_to_lba(uint32_t cluster) {
    return cluster_begin_lba + (cluster - 2) * sectors_per_cluster;
}

static int read_cluster(uint32_t cluster, void *buf) {
    uint32_t lba = cluster_to_lba(cluster);
    uint8_t *p = (uint8_t*)buf;
    for (uint32_t i = 0; i < sectors_per_cluster; i++) {
        if (!read_sector(lba + i, p + i * bytes_per_sector)) return 0;
    }
    return 1;
}

static int write_cluster(uint32_t cluster, const void *buf) {
    uint32_t lba = cluster_to_lba(cluster);
    const uint8_t *p = (const uint8_t*)buf;
    for (uint32_t i = 0; i < sectors_per_cluster; i++) {
        if (!write_sector(lba + i, p + i * bytes_per_sector)) return 0;
    }
    return 1;
}

static uint32_t fat_get(uint32_t cluster) {
    uint32_t offset = cluster * 4;
    uint32_t sec = fat_begin_lba + (offset / bytes_per_sector);
    uint32_t idx = offset % bytes_per_sector;
    if (fat_cache_sector != sec) {
        if (!read_sector(sec, fat_sector_buf)) return 0x0FFFFFF7;
        fat_cache_sector = sec;
    }
    uint32_t val = *(uint32_t*)(fat_sector_buf + idx);
    return val & 0x0FFFFFFF;
}

static int fat_set(uint32_t cluster, uint32_t value) {
    uint32_t offset = cluster * 4;
    uint32_t sec = fat_begin_lba + (offset / bytes_per_sector);
    uint32_t idx = offset % bytes_per_sector;
    uint8_t buf[512];
    if (!read_sector(sec, buf)) return 0;
    uint32_t *p = (uint32_t*)(buf + idx);
    *p = (*p & 0xF0000000) | (value & 0x0FFFFFFF);
    for (uint8_t f = 0; f < bpb.fat_count; f++) {
        if (!write_sector(sec + (uint32_t)f * bpb.fat_size32, buf)) return 0;
    }
    if (fat_cache_sector == sec) memcpy(fat_sector_buf, buf, 512);
    return 1;
}

static uint32_t alloc_cluster(void) {
    for (uint32_t c = 2; c < total_clusters + 2; c++) {
        uint32_t v = fat_get(c);
        if (v == 0) {
            if (!fat_set(c, 0x0FFFFFF8)) return 0;
            memset(cluster_buf, 0, sectors_per_cluster * bytes_per_sector);
            write_cluster(c, cluster_buf);
            return c;
        }
    }
    return 0;
}

static void free_chain(uint32_t cluster) {
    while (cluster >= 2 && cluster < 0x0FFFFFF8) {
        uint32_t next = fat_get(cluster);
        fat_set(cluster, 0);
        if (next >= 0x0FFFFFF8 || next < 2) break;
        cluster = next;
    }
}

static void name_to_83(const char *name, char out[11]) {
    memset(out, ' ', 11);
    int i = 0, j = 0;
    const char *base = name;
    for (const char *p = name; *p; p++) if (*p == '/') base = p + 1;
    while (base[i] && base[i] != '.' && j < 8) {
        char c = base[i++]; if (c >= 'a' && c <= 'z') c -= 32; out[j++] = c;
    }
    while (base[i] && base[i] != '.') i++;
    if (base[i] == '.') {
        i++; j = 8;
        while (base[i] && j < 11) { char c = base[i++]; if (c >= 'a' && c <= 'z') c -= 32; out[j++] = c; }
    }
}

static void fatname_to_str(const char in[11], char *out, size_t outsz) {
    size_t p = 0;
    for (int i = 0; i < 8 && in[i] != ' '; i++) if (p + 1 < outsz) out[p++] = in[i];
    int hasExt = 0; for (int i = 8; i < 11; i++) if (in[i] != ' ') hasExt = 1;
    if (hasExt) {
        if (p + 1 < outsz) out[p++] = '.';
        for (int i = 8; i < 11 && in[i] != ' '; i++) if (p + 1 < outsz) out[p++] = in[i];
    }
    if (p == 0 && outsz) { out[p++] = '?'; }
    out[p] = 0;
}

static int is_root_path(const char *path) {
    return !path || streq(path, "/") || streq(path, "");
}

static const char *skip_slash(const char *path) {
    while (path && *path == '/') path++;
    return path;
}
static uint32_t find_in_dir(uint32_t dir_cluster, const char *name, fat_dirent_t *out, uint32_t *out_sector, uint32_t *out_offset) {
    char want[11]; name_to_83(name, want);
    uint32_t cluster = dir_cluster;
    while (cluster >= 2 && cluster < 0x0FFFFFF8) {
        if (!read_cluster(cluster, cluster_buf)) return 0;
        uint32_t entries = (sectors_per_cluster * bytes_per_sector) / 32;
        for (uint32_t i = 0; i < entries; i++) {
            fat_dirent_t *de = (fat_dirent_t*)(cluster_buf + i * 32);
            if ((uint8_t)de->name[0] == 0x00) return 0;
            if ((uint8_t)de->name[0] == 0xE5) continue;
            if (de->attr == ATTR_LFN) continue;
            if (de->attr & ATTR_VOLUME_ID) continue;
            int match = 1; for (int j = 0; j < 11; j++) if (de->name[j] != want[j]) { match = 0; break; }
            if (match) {
                if (out) *out = *de;
                if (out_sector) *out_sector = cluster_to_lba(cluster) + (i * 32) / bytes_per_sector;
                if (out_offset) *out_offset = (i * 32) % bytes_per_sector;
                return cluster;
            }
        }
        uint32_t next = fat_get(cluster);
        if (next >= 0x0FFFFFF8 || next < 2) break;
        cluster = next;
    }
    return 0;
}

static uint32_t resolve_parent_dir(const char *path, char *leaf, size_t leaf_sz) {
    /* returns dir cluster of parent, copies leaf name */
    const char *p = skip_slash(path);
    if (!*p) { if (leaf_sz) leaf[0]=0; return root_dir_cluster; }
    char comp[13];
    uint32_t dir = root_dir_cluster;
    while (*p) {
        size_t i=0;
        while (p[i] && p[i] != '/' && i < sizeof(comp)-1) { comp[i]=p[i]; i++; }
        comp[i]=0;
        while (p[i] == '/') i++;
        if (p[i] == 0) {
            /* leaf */
            size_t j=0; while (comp[j] && j+1<leaf_sz) { leaf[j]=comp[j]; j++; } leaf[j]=0;
            return dir;
        }
        /* intermediate */
        fat_dirent_t de;
        uint32_t found = find_in_dir(dir, comp, &de, NULL, NULL);
        if (!found || !(de.attr & ATTR_DIRECTORY)) return 0;
        dir = ((uint32_t)de.fst_clus_hi << 16) | de.fst_clus_lo;
        if (dir == 0) dir = root_dir_cluster;
        p += i;
    }
    if (leaf_sz) leaf[0]=0;
    return dir;
}

static uint32_t resolve_path(const char *path, fat_dirent_t *out) {
    if (is_root_path(path)) {
        if (out) { memset(out,0,sizeof(*out)); out->attr = ATTR_DIRECTORY; out->fst_clus_hi=(uint16_t)(root_dir_cluster>>16); out->fst_clus_lo=(uint16_t)root_dir_cluster; }
        return root_dir_cluster;
    }
    const char *p = skip_slash(path);
    uint32_t dir = root_dir_cluster;
    char comp[13];
    fat_dirent_t de;
    while (*p) {
        size_t i=0; while (p[i] && p[i] != '/' && i < sizeof(comp)-1) { comp[i]=p[i]; i++; }
        comp[i]=0; while (p[i]=='/') i++;
        uint32_t found = find_in_dir(dir, comp, &de, NULL, NULL);
        if (!found) return 0;
        if (p[i] == 0) { if (out) *out = de; return dir; }
        if (!(de.attr & ATTR_DIRECTORY)) return 0;
        dir = ((uint32_t)de.fst_clus_hi << 16) | de.fst_clus_lo;
        if (dir == 0) dir = root_dir_cluster;
        p += i;
    }
    return 0;
}

static int dir_find_empty_slot(uint32_t dir_cluster, uint32_t *out_sector, uint32_t *out_offset) {
    uint32_t cluster = dir_cluster;
    uint32_t last = dir_cluster;
    while (cluster >= 2 && cluster < 0x0FFFFFF8) {
        last = cluster;
        if (!read_cluster(cluster, cluster_buf)) return 0;
        uint32_t entries = (sectors_per_cluster * bytes_per_sector) / 32;
        for (uint32_t i = 0; i < entries; i++) {
            fat_dirent_t *de = (fat_dirent_t*)(cluster_buf + i * 32);
            if ((uint8_t)de->name[0] == 0x00 || (uint8_t)de->name[0] == 0xE5) {
                *out_sector = cluster_to_lba(cluster) + (i * 32) / bytes_per_sector;
                *out_offset = (i * 32) % bytes_per_sector;
                return 1;
            }
        }
        uint32_t next = fat_get(cluster);
        if (next >= 0x0FFFFFF8 || next < 2) break;
        cluster = next;
    }
    /* extend directory */
    uint32_t nc = alloc_cluster();
    if (!nc) return 0;
    fat_set(last, nc);
    fat_set(nc, 0x0FFFFFF8);
    *out_sector = cluster_to_lba(nc);
    *out_offset = 0;
    return 1;
}

static int dir_write_entry(uint32_t sector, uint32_t offset, const fat_dirent_t *de) {
    if (!read_sector(sector, sector_buf)) return 0;
    memcpy(sector_buf + offset, de, sizeof(*de));
    return write_sector(sector, sector_buf);
}

static int create_entry(const char *path, uint8_t attr) {
    char leaf[13];
    fat_dirent_t existing;
    if (!ready) return 0;
    if (fat32_exists(path)) return 0;
    uint32_t parent = resolve_parent_dir(path, leaf, sizeof(leaf));
    if (parent < 2 || leaf[0] == 0) return 0;
    /* ensure parent exists */
    (void)existing;

    uint32_t sec=0, off=0;
    if (!dir_find_empty_slot(parent, &sec, &off)) return 0;

    fat_dirent_t de; memset(&de, 0, sizeof(de));
    name_to_83(leaf, de.name);
    de.attr = attr;
    if (attr & ATTR_DIRECTORY) {
        uint32_t c = alloc_cluster();
        if (!c) return 0;
        de.fst_clus_hi = (uint16_t)(c >> 16);
        de.fst_clus_lo = (uint16_t)(c & 0xFFFF);
        /* create . and .. */
        memset(cluster_buf, 0, sectors_per_cluster * bytes_per_sector);
        fat_dirent_t *dot = (fat_dirent_t*)cluster_buf;
        fat_dirent_t *dotdot = (fat_dirent_t*)(cluster_buf + 32);
        memset(dot, 0, sizeof(*dot)); memset(dotdot, 0, sizeof(*dotdot));
        memset(dot->name, ' ', 11); dot->name[0]='.'; dot->attr=ATTR_DIRECTORY; dot->fst_clus_hi=de.fst_clus_hi; dot->fst_clus_lo=de.fst_clus_lo;
        memset(dotdot->name, ' ', 11); dotdot->name[0]='.'; dotdot->name[1]='.'; dotdot->attr=ATTR_DIRECTORY;
        uint32_t pclus = parent == root_dir_cluster ? 0 : parent;
        dotdot->fst_clus_hi=(uint16_t)(pclus>>16); dotdot->fst_clus_lo=(uint16_t)(pclus&0xFFFF);
        write_cluster(c, cluster_buf);
    }
    return dir_write_entry(sec, off, &de);
}

int fat32_mount(void) {
    ready = 0;
    fat_cache_sector = 0xFFFFFFFF;
    if (!ata_is_present()) return 0;
    if (!read_sector(0, sector_buf)) return 0;
    memcpy(&bpb, sector_buf, sizeof(bpb));
    if (bpb.bytes_per_sector != 512) return 0;
    if (bpb.sectors_per_cluster == 0 || bpb.sectors_per_cluster > 16) return 0;
    if (bpb.fat_count == 0) return 0;
    if (bpb.fat_size32 == 0) return 0; /* not FAT32 */

    bytes_per_sector = bpb.bytes_per_sector;
    sectors_per_cluster = bpb.sectors_per_cluster;
    fat_begin_lba = bpb.reserved_sectors;
    cluster_begin_lba = bpb.reserved_sectors + (uint32_t)bpb.fat_count * bpb.fat_size32;
    root_dir_cluster = bpb.root_cluster;
    uint32_t total_sectors = bpb.total_sectors32 ? bpb.total_sectors32 : bpb.total_sectors16;
    uint32_t data_sectors = total_sectors - cluster_begin_lba;
    total_clusters = data_sectors / sectors_per_cluster;
    ready = 1;
    return 1;
}

int fat32_init(void) {
    ready = 0;
    if (ata_is_present()) {
        if (fat32_mount()) { log_info("FAT32 mounted"); return 1; }
    }
    log_info("FAT32 not mounted");
    return 0;
}

int fat32_is_ready(void) { return ready && ata_is_present(); }
uint32_t fat32_total_sectors(void) { return bpb.total_sectors32 ? bpb.total_sectors32 : bpb.total_sectors16; }

uint32_t fat32_free_clusters(void) {
    uint32_t freec = 0;
    if (!fat32_is_ready()) return 0;
    for (uint32_t c=2; c<total_clusters+2 && c<65536; c++) { /* sample limit for speed */
        if (fat_get(c)==0) freec++;
    }
    return freec;
}

int fat32_list_dir(const char *path, char *buffer, size_t buffer_size) {
    if (!fat32_is_ready() || !buffer || buffer_size == 0) return 0;
    buffer[0] = 0;
    fat_dirent_t de;
    uint32_t dir = root_dir_cluster;
    if (!is_root_path(path)) {
        uint32_t found = resolve_path(path, &de);
        if (!found || !(de.attr & ATTR_DIRECTORY)) return -1;
        dir = ((uint32_t)de.fst_clus_hi << 16) | de.fst_clus_lo;
        if (dir == 0) dir = root_dir_cluster;
    }
    size_t off = 0;
    uint32_t cluster = dir;
    while (cluster >= 2 && cluster < 0x0FFFFFF8) {
        if (!read_cluster(cluster, cluster_buf)) break;
        uint32_t entries = (sectors_per_cluster * bytes_per_sector) / 32;
        for (uint32_t i=0;i<entries;i++) {
            fat_dirent_t *e = (fat_dirent_t*)(cluster_buf + i*32);
            if ((uint8_t)e->name[0] == 0x00) { buffer[off]=0; return (int)off; }
            if ((uint8_t)e->name[0] == 0xE5) continue;
            if (e->attr == ATTR_LFN || (e->attr & ATTR_VOLUME_ID)) continue;
            char name[16]; fatname_to_str(e->name, name, sizeof(name));
            if (streq(name, ".") || streq(name, "..")) continue;
            size_t nlen = strlen(name);
            if (off + nlen + 2 >= buffer_size) { buffer[off]=0; return (int)off; }
            memcpy(buffer+off, name, nlen); off+=nlen;
            if (e->attr & ATTR_DIRECTORY) buffer[off++]='/';
            buffer[off++]='\n'; buffer[off]=0;
        }
        uint32_t next = fat_get(cluster);
        if (next >= 0x0FFFFFF8 || next < 2) break;
        cluster = next;
    }
    return (int)off;
}

int fat32_read_file(const char *path, char *buffer, size_t buffer_size, size_t *out_size) {
    if (!fat32_is_ready() || !path || !buffer || buffer_size == 0) return 0;
    char leaf[13]; fat_dirent_t de;
    uint32_t parent = resolve_parent_dir(path, leaf, sizeof(leaf));
    if (parent < 2 || leaf[0]==0) return 0;
    if (!find_in_dir(parent, leaf, &de, NULL, NULL)) return 0;
    if (de.attr & ATTR_DIRECTORY) return 0;
    uint32_t cluster = ((uint32_t)de.fst_clus_hi << 16) | de.fst_clus_lo;
    uint32_t remaining = de.file_size;
    size_t out = 0;
    while (cluster >= 2 && cluster < 0x0FFFFFF8 && remaining > 0 && out + 1 < buffer_size) {
        if (!read_cluster(cluster, cluster_buf)) break;
        uint32_t chunk = sectors_per_cluster * bytes_per_sector;
        if (chunk > remaining) chunk = remaining;
        for (uint32_t i=0; i<chunk && out + 1 < buffer_size; i++) buffer[out++] = (char)cluster_buf[i];
        remaining -= chunk;
        uint32_t next = fat_get(cluster);
        if (next >= 0x0FFFFFF8 || next < 2) break;
        cluster = next;
    }
    buffer[out] = 0;
    if (out_size) *out_size = out;
    return 1;
}

int fat32_exists(const char *path) {
    fat_dirent_t de;
    if (!fat32_is_ready()) return 0;
    if (is_root_path(path)) return 1;
    char leaf[13];
    uint32_t parent = resolve_parent_dir(path, leaf, sizeof(leaf));
    if (parent < 2 || leaf[0]==0) return 0;
    return find_in_dir(parent, leaf, &de, NULL, NULL) != 0;
}

int fat32_is_dir(const char *path) {
    fat_dirent_t de;
    if (!fat32_is_ready()) return 0;
    if (is_root_path(path)) return 1;
    char leaf[13];
    uint32_t parent = resolve_parent_dir(path, leaf, sizeof(leaf));
    if (parent < 2 || leaf[0]==0) return 0;
    if (!find_in_dir(parent, leaf, &de, NULL, NULL)) return 0;
    return (de.attr & ATTR_DIRECTORY) != 0;
}

int fat32_create_file(const char *path) {
    return create_entry(path, 0x20);
}

int fat32_mkdir(const char *path) {
    return create_entry(path, ATTR_DIRECTORY);
}

int fat32_remove(const char *path) {
    if (!fat32_is_ready()) return 0;
    char leaf[13]; fat_dirent_t de; uint32_t sec=0, off=0;
    uint32_t parent = resolve_parent_dir(path, leaf, sizeof(leaf));
    if (parent < 2 || leaf[0]==0) return 0;
    if (!find_in_dir(parent, leaf, &de, &sec, &off)) return 0;
    uint32_t first = ((uint32_t)de.fst_clus_hi << 16) | de.fst_clus_lo;
    if (de.attr & ATTR_DIRECTORY) {
        /* only remove empty dir */
        uint32_t cluster = first;
        if (cluster >= 2) {
            if (!read_cluster(cluster, cluster_buf)) return 0;
            uint32_t entries = (sectors_per_cluster * bytes_per_sector) / 32;
            for (uint32_t i=0;i<entries;i++) {
                fat_dirent_t *e=(fat_dirent_t*)(cluster_buf+i*32);
                if ((uint8_t)e->name[0]==0x00) break;
                if ((uint8_t)e->name[0]==0xE5) continue;
                if (e->attr==ATTR_LFN) continue;
                char n[16]; fatname_to_str(e->name,n,sizeof(n));
                if (streq(n,".")||streq(n,"..")) continue;
                return 0; /* not empty */
            }
        }
    }
    if (first >= 2) free_chain(first);
    de.name[0] = (char)0xE5;
    return dir_write_entry(sec, off, &de);
}

int fat32_write_file(const char *path, const char *buffer, size_t size) {
    if (!fat32_is_ready() || !path || !buffer) return 0;
    char leaf[13]; fat_dirent_t de; uint32_t sec=0, off=0;
    uint32_t parent = resolve_parent_dir(path, leaf, sizeof(leaf));
    if (parent < 2 || leaf[0]==0) return 0;
    if (!find_in_dir(parent, leaf, &de, &sec, &off)) {
        if (!fat32_create_file(path)) return 0;
        if (!find_in_dir(parent, leaf, &de, &sec, &off)) return 0;
    }
    if (de.attr & ATTR_DIRECTORY) return 0;

    uint32_t old = ((uint32_t)de.fst_clus_hi << 16) | de.fst_clus_lo;
    if (old >= 2) free_chain(old);

    uint32_t first = 0, prev = 0;
    size_t remaining = size;
    size_t pos = 0;
    uint32_t cluster_size = sectors_per_cluster * bytes_per_sector;
    if (size == 0) {
        first = 0;
    } else {
        while (remaining > 0) {
            uint32_t c = alloc_cluster();
            if (!c) return 0;
            if (!first) first = c;
            if (prev) fat_set(prev, c);
            fat_set(c, 0x0FFFFFF8);
            memset(cluster_buf, 0, cluster_size);
            size_t chunk = remaining > cluster_size ? cluster_size : remaining;
            memcpy(cluster_buf, buffer + pos, chunk);
            if (!write_cluster(c, cluster_buf)) return 0;
            pos += chunk;
            remaining -= chunk;
            prev = c;
        }
    }
    de.fst_clus_hi = (uint16_t)(first >> 16);
    de.fst_clus_lo = (uint16_t)(first & 0xFFFF);
    de.file_size = (uint32_t)size;
    return dir_write_entry(sec, off, &de);
}

int fat32_format(void) {
    if (!ata_is_present()) return 0;
    /* Format disk as FAT32 (superfloppy) 1024MB */
    uint32_t total_sectors = 1024u * 1024u * 2u; /* 1024MB / 512 */
    uint16_t reserved = 32;
    uint8_t fats = 2;
    uint8_t spc = 8; /* 4KB clusters */
    /* compute fat size */
    uint32_t fat_size = 1;
    while (1) {
        uint32_t data = total_sectors - reserved - (uint32_t)fats * fat_size;
        uint32_t clusters = data / spc;
        uint32_t needed = ((clusters + 2) * 4 + 511) / 512;
        if (needed == fat_size) break;
        fat_size = needed;
    }

    memset(&bpb, 0, sizeof(bpb));
    bpb.jmp[0]=0xEB; bpb.jmp[1]=0x58; bpb.jmp[2]=0x90;
    memcpy(bpb.oem, "METROOS ", 8);
    bpb.bytes_per_sector = 512;
    bpb.sectors_per_cluster = spc;
    bpb.reserved_sectors = reserved;
    bpb.fat_count = fats;
    bpb.root_entry_count = 0;
    bpb.total_sectors16 = 0;
    bpb.media = 0xF8;
    bpb.fat_size16 = 0;
    bpb.sectors_per_track = 63;
    bpb.head_count = 255;
    bpb.hidden_sectors = 0;
    bpb.total_sectors32 = total_sectors;
    bpb.fat_size32 = fat_size;
    bpb.fs_version = 0;
    bpb.root_cluster = 2;
    bpb.fs_info = 1;
    bpb.backup_boot = 6;
    bpb.drive_number = 0x80;
    bpb.boot_sig = 0x29;
    bpb.volume_id = 0x12345678;
    memcpy(bpb.volume_label, "METRO OS   ", 11);
    memcpy(bpb.fs_type, "FAT32   ", 8);

    /* write boot sector */
    memset(sector_buf, 0, 512);
    memcpy(sector_buf, &bpb, sizeof(bpb));
    sector_buf[510]=0x55; sector_buf[511]=0xAA;
    if (!write_sector(0, sector_buf)) return 0;
    /* backup boot */
    if (!write_sector(6, sector_buf)) return 0;

    /* FSInfo */
    memset(sector_buf, 0, 512);
    *(uint32_t*)(sector_buf + 0) = 0x41615252;
    *(uint32_t*)(sector_buf + 484) = 0x61417272;
    *(uint32_t*)(sector_buf + 488) = 0xFFFFFFFF;
    *(uint32_t*)(sector_buf + 492) = 2;
    sector_buf[510]=0x55; sector_buf[511]=0xAA;
    if (!write_sector(1, sector_buf)) return 0;
    if (!write_sector(7, sector_buf)) return 0;

    /* zero FATs */
    memset(sector_buf, 0, 512);
    for (uint32_t i=0; i<fat_size * fats; i++) {
        if (!write_sector(reserved + i, sector_buf)) return 0;
    }

    /* FAT entries 0,1,2 */
    memset(sector_buf, 0, 512);
    uint32_t *e = (uint32_t*)sector_buf;
    e[0] = 0x0FFFFFF8;
    e[1] = 0x0FFFFFFF;
    e[2] = 0x0FFFFFF8; /* root cluster EOC */
    if (!write_sector(reserved, sector_buf)) return 0;
    if (!write_sector(reserved + fat_size, sector_buf)) return 0;

    /* zero root cluster */
    memset(sector_buf, 0, 512);
    uint32_t root_lba = reserved + (uint32_t)fats * fat_size; /* cluster 2 */
    for (uint8_t i=0;i<spc;i++) {
        if (!write_sector(root_lba + i, sector_buf)) return 0;
    }

    return fat32_mount();
}