#include "interrupts.h"
#include "timer.h"
#include "vic.h"
#include "scheduler.h"

void interrupts_enable(void) {
#if defined(ARCH_ARM64)
    (void)0;
#else
    __asm__ volatile("cpsie i");
#endif
}

void c_irq_handler(void) {
#if defined(ARCH_ARM64)
    (void)0;
#else
    if (vic_irq_status() & (1u << 4)) {
        timer_clear_irq();
        scheduler_tick(1);
    }
    vic_acknowledge();
#endif
}
