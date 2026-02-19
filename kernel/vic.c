#include "vic.h"

#if defined(ARCH_ARM64)
void vic_enable_irq(uint32_t irq) {
    (void)irq;
}

uint32_t vic_irq_status(void) {
    return 0;
}

void vic_acknowledge(void) {
}
#else
#define VIC_BASE       0x10140000
#define VIC_IRQ_STATUS (*(volatile uint32_t *)(VIC_BASE + 0x00))
#define VIC_INT_ENABLE (*(volatile uint32_t *)(VIC_BASE + 0x10))
#define VIC_VECT_ADDR  (*(volatile uint32_t *)(VIC_BASE + 0x30))

void vic_enable_irq(uint32_t irq) {
    VIC_INT_ENABLE = (1u << irq);
}

uint32_t vic_irq_status(void) {
    return VIC_IRQ_STATUS;
}

void vic_acknowledge(void) {
    VIC_VECT_ADDR = 0;
}
#endif
