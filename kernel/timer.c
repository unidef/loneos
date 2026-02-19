#include "timer.h"

#if defined(ARCH_ARM64)
static uint64_t g_start = 0;
static uint32_t g_tick_hz = 1000;

static inline uint64_t read_cntvct(void) {
    uint64_t v;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(v));
    return v;
}

static inline uint32_t read_cntfrq(void) {
    uint64_t v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return (uint32_t)v;
}

void timer_init(uint32_t ticks) {
    if (ticks > 0) {
        g_tick_hz = ticks;
    }
    g_start = read_cntvct();
}

void timer_clear_irq(void) {
}

uint32_t timer_get_ticks(void) {
    uint64_t now = read_cntvct();
    uint32_t freq = read_cntfrq();
    uint64_t delta = now - g_start;
    return (uint32_t)((delta * g_tick_hz) / freq);
}
#else
#define TIMER0_BASE 0x101E2000
#define TIMER_LOAD  (*(volatile uint32_t *)(TIMER0_BASE + 0x00))
#define TIMER_CTRL  (*(volatile uint32_t *)(TIMER0_BASE + 0x08))
#define TIMER_INTCLR (*(volatile uint32_t *)(TIMER0_BASE + 0x0C))

static volatile uint32_t g_ticks = 0;

void timer_init(uint32_t ticks) {
    TIMER_LOAD = ticks;
    TIMER_CTRL = 0xE2;
}

void timer_clear_irq(void) {
    TIMER_INTCLR = 1;
    g_ticks++;
}

uint32_t timer_get_ticks(void) {
    return g_ticks;
}
#endif
