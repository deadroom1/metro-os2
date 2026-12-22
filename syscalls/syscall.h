#ifndef SYSCALL_H
#define SYSCALL_H

#include "../lib/types.h"

void syscall_init(void);
uint32_t syscall_dispatch(uint32_t number, uint32_t arg0, uint32_t arg1, uint32_t arg2);
uint32_t syscall_table_dispatch(uint32_t number, uint32_t arg0, uint32_t arg1, uint32_t arg2);

#endif
