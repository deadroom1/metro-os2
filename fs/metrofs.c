#include "metrofs.h"
#include "../drivers/ata.h"
#include "../utils/string.h"

int metrofs_check(void) {
    uint8_t sector[512];
    metrofs_superblock_t *sb;
    if (!ata_is_present()) return 0;
    memset(sector, 0, sizeof(sector));
    if (!ata_read28(0, 1, sector)) return 0;
    sb = (metrofs_superblock_t *)sector;
    return (sb->magic == METROFS_MAGIC && sb->version == 1);
}

int metrofs_format(void) {
    uint8_t sector[512];
    metrofs_superblock_t *sb;
    if (!ata_is_present()) return 0;
    memset(sector, 0, sizeof(sector));
    sb = (metrofs_superblock_t *)sector;
    sb->magic = METROFS_MAGIC;
    sb->version = 1;
    sb->sector_count = 2048;
    sb->reserved = 0;
    if (!ata_write28(0, 1, sector)) return 0;
    /* clear a few metadata sectors */
    memset(sector, 0, sizeof(sector));
    for (uint32_t lba = 1; lba < 8; lba++) {
        if (!ata_write28(lba, 1, sector)) return 0;
    }
    return 1;
}