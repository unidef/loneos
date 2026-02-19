#include "uart.h"

#if defined(ARCH_ARM64) || defined(PLATFORM_VIRT)
#define UART0_BASE 0x09000000
#else
#define UART0_BASE 0x101f1000
#endif
#define UARTDR     (*(volatile uint32_t *)(UART0_BASE + 0x00))
#define UARTFR     (*(volatile uint32_t *)(UART0_BASE + 0x18))

#define UARTFR_TXFF (1 << 5)
#define UARTFR_RXFE (1 << 4)

static inline void cpu_relax(void) {
#if defined(ARCH_ARM64)
    __asm__ volatile("yield" ::: "memory");
#else
    __asm__ volatile("nop" ::: "memory");
#endif
}

void uart_init(void) {
}

void uart_putc(char c) {
    if (c == '\n') {
        uart_putc('\r');
    }
    while (UARTFR & UARTFR_TXFF) {
        cpu_relax();
    }
    UARTDR = (uint32_t)c;
}

void uart_puts(const char *s) {
    while (*s) {
        uart_putc(*s++);
    }
}

char uart_getc(void) {
    while (UARTFR & UARTFR_RXFE) {
        cpu_relax();
    }
    return (char)UARTDR;
}
