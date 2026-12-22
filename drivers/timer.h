#ifndef TIMER_H
#define TIMER_H

#include "types.h"

void timer_init(void);
uint32_t timer_ticks(void);
void timer_sleep(uint32_t ms);
void timer_tick(void);
uint32_t timer_get_hz(void);

#endif
