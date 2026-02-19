#include "smp.h"
#include "uart.h"

#define SMP_MAX_CORES 8u

volatile uint64_t g_smp_release_mask = 0;
static volatile uint32_t g_smp_online = 1;

static inline void cpu_relax(void) {
#if defined(ARCH_ARM64)
    __asm__ volatile("yield" ::: "memory");
#else
    __asm__ volatile("nop" ::: "memory");
#endif
}

#if defined(ARCH_ARM64)
static uint32_t read_core_id(void) {
    uint64_t mpidr;
    __asm__ volatile("mrs %0, mpidr_el1" : "=r"(mpidr));
    return (uint32_t)(mpidr & 0xffu);
}
#else
static uint32_t read_core_id(void) {
    return 0;
}
#endif

static void u32_to_str(uint32_t value, char *out, int max) {
    int i = 0;
    char tmp[16];
    int j = 0;
    if (max <= 1) {
        return;
    }
    if (value == 0) {
        out[0] = '0';
        out[1] = 0;
        return;
    }
    while (value > 0 && j < (int)sizeof(tmp)) {
        tmp[j++] = (char)('0' + (value % 10u));
        value /= 10u;
    }
    while (j > 0 && i < (max - 1)) {
        out[i++] = tmp[--j];
    }
    out[i] = 0;
}

void smp_init(void) {
#if defined(ARCH_ARM64)
    g_smp_release_mask = 0;
    for (uint32_t i = 1; i < SMP_MAX_CORES; i++) {
        g_smp_release_mask |= (1ull << i);
    }
#else
    g_smp_release_mask = 0;
#endif
}

void smp_report(void) {
    char buf[32];
    uart_puts("SMP online cores: ");
    u32_to_str(g_smp_online, buf, (int)sizeof(buf));
    uart_puts(buf);
    uart_puts("\n");
}

uint32_t smp_online_count(void) {
    return g_smp_online;
}

void smp_secondary_main(uint64_t core_id) {
    char buf[32];
    (void)read_core_id();

    g_smp_online++;

    uart_puts("SMP secondary core online: ");
    u32_to_str((uint32_t)core_id, buf, (int)sizeof(buf));
    uart_puts(buf);
    uart_puts("\n");

    while (1) {
#if defined(ARCH_ARM64)
        __asm__ volatile("wfe" ::: "memory");
#else
        cpu_relax();
#endif
    }
}
