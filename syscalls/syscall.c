#include "syscall.h"
#include "../utils/log.h"

void syscall_init(void) {
    log_info("Syscall subsystem initialized");
}

uint32_t syscall_dispatch(uint32_t number, uint32_t arg0, uint32_t arg1, uint32_t arg2) {
    return syscall_table_dispatch(number, arg0, arg1, arg2);
}
