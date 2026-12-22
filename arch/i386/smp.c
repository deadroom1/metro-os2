#include "smp.h"
#include "../../utils/log.h"

static smp_info_t smp_state = {
    .status = SMP_STATUS_UNAVAILABLE,
    .cpu_count = 1,
    .flags = 0
};

void smp_init(void) {
    smp_state.status = SMP_STATUS_PRESENT;
    smp_state.cpu_count = 1;
    smp_state.flags = 0x1;
    log_info("SMP subsystem initialized");
}

smp_info_t smp_get_info(void) {
    return smp_state;
}

int smp_is_available(void) {
    return smp_state.status == SMP_STATUS_PRESENT;
}
