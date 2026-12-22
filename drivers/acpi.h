#ifndef ACPI_H
#define ACPI_H

#include "../lib/types.h"

typedef enum {
    ACPI_STATUS_NONE = 0,
    ACPI_STATUS_PRESENT,
    ACPI_STATUS_UNAVAILABLE
} acpi_status_t;

typedef struct {
    acpi_status_t status;
    uint32_t revision;
    uint32_t flags;
} acpi_info_t;

void acpi_init(void);
acpi_info_t acpi_get_info(void);
int acpi_is_available(void);

#endif
