#ifndef SMP_H
#define SMP_H

#include "../../lib/types.h"

typedef enum {
    SMP_STATUS_NONE = 0,
    SMP_STATUS_PRESENT,
    SMP_STATUS_UNAVAILABLE
} smp_status_t;

typedef struct {
    smp_status_t status;
    uint32_t cpu_count;
    uint32_t flags;
} smp_info_t;

void smp_init(void);
smp_info_t smp_get_info(void);
int smp_is_available(void);

#endif
