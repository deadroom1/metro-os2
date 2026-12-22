#ifndef METROFS_H
#define METROFS_H

#include "../lib/types.h"

#define METROFS_MAGIC 0x3153464Du /* "MFS1" */

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t sector_count;
    uint32_t reserved;
} metrofs_superblock_t;

int metrofs_check(void);
int metrofs_format(void);

#endif