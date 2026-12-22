#include "timer.h"
#include "../arch/i386/ports.h"
#include "../interrupts/irq.h"
#include "../process/scheduler.h"
#include "../utils/log.h"

#define PIT_HZ 100u

static volatile uint32_t timer_ticks_count = 0;
static uint32_t timer_hz = PIT_HZ;

static void timer_irq_handler(void) {
    timer_ticks_count++;
    scheduler_tick();
}

void timer_init(void) {
    uint32_t divisor = 1193180u / PIT_HZ;
    timer_ticks_count = 0;
    timer_hz = PIT_HZ;
    scheduler_init();
    irq_install_handler(0, timer_irq_handler);

    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));

    log_info("Timer subsystem initialized");
}

uint32_t timer_ticks(void) {
    return timer_ticks_count;
}

uint32_t timer_get_hz(void) {
    return timer_hz;
}

void timer_sleep(uint32_t ms) {
    uint32_t start = timer_ticks_count;
    uint32_t ticks_needed = (ms * timer_hz + 999u) / 1000u;
    if (ticks_needed == 0) ticks_needed = 1;

    /* if interrupts are enabled, sleep by ticks; otherwise busy wait */
    uint32_t eflags = 0;
    __asm__ volatile ("pushfl; popl %0" : "=r"(eflags));
    if (eflags & 0x200) {
        while ((uint32_t)(timer_ticks_count - start) < ticks_needed) {
            __asm__ volatile ("hlt");
        }
    } else {
        volatile uint32_t counter = ms * 5000u;
        while (counter--) __asm__ volatile ("nop");
    }
}

void timer_tick(void) {
    timer_irq_handler();
}