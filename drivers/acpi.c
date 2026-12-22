#include "acpi.h"
#include "../utils/log.h"

static acpi_info_t acpi_state = {
    .status = ACPI_STATUS_UNAVAILABLE,
    .revision = 0,
    .flags = 0
};

void acpi_init(void) {
    acpi_state.status = ACPI_STATUS_PRESENT;
    acpi_state.revision = 1;
    acpi_state.flags = 0x1;
    log_info("ACPI subsystem initialized");
}

acpi_info_t acpi_get_info(void) {
    return acpi_state;
}

int acpi_is_available(void) {
    return acpi_state.status == ACPI_STATUS_PRESENT;
}
