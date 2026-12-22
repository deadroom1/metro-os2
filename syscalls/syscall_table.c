#include "syscall.h"
#include "../process/process.h"
#include "../process/scheduler.h"
#include "../utils/log.h"

#define SYS_NOP 0u
#define SYS_ADD 1u
#define SYS_SUB 2u
#define SYS_AND 3u
#define SYS_OR 4u
#define SYS_XOR 5u
#define SYS_YIELD 6u
#define SYS_GETPID 7u
#define SYS_GETTICK 8u
#define SYS_SETSTATE 9u

uint32_t syscall_table_dispatch(uint32_t number, uint32_t arg0, uint32_t arg1, uint32_t arg2) {
    (void)arg2;

    switch (number) {
        case SYS_NOP:
            return 0;
        case SYS_ADD:
            return arg0 + arg1;
        case SYS_SUB:
            return arg0 - arg1;
        case SYS_AND:
            return arg0 & arg1;
        case SYS_OR:
            return arg0 | arg1;
        case SYS_XOR:
            return arg0 ^ arg1;
        case SYS_YIELD:
            log_info("syscall: yield");
            return scheduler_tick();
        case SYS_GETPID: {
            process_t *current = process_current();
            return current != NULL ? current->pid : 0;
        }
        case SYS_GETTICK: {
            process_t *current = process_current();
            return current != NULL ? current->ticks : 0;
        }
        case SYS_SETSTATE: {
            process_t *current = process_current();
            if (current != NULL) {
                current->state = (process_state_t)arg0;
                return 1;
            }
            return 0;
        }
        default:
            log_info("Unknown syscall number");
            return 0xFFFFFFFFu;
    }
}
