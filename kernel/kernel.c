#include "types.h"
#include "uart.h"
#include "timer.h"
#include "vic.h"
#include "interrupts.h"
#include "fs.h"
#include "driver.h"
#include "smp.h"
#include "swap.h"
#include "scheduler.h"

extern void enter_user_mode(uint32_t user_sp, void (*entry)(void));
extern void user_entry(void);
extern uint32_t __user_stack_top;

static void banner(void) {
    uart_puts("LoneOS booting on ARM/QEMU...\n");
}

void kernel_main(void) {
    uart_init();
    banner();

    smp_init();

    driver_init_registry();
    driver_register_builtin();
    driver_probe_all();

    swap_init();
    scheduler_init();

    smp_report();

    interrupts_enable();

    uart_puts("Starting userland...\n\n");
    enter_user_mode((uint32_t)&__user_stack_top, user_entry);

    uart_puts("Userland returned. Halting.\n");
    while (1) {
    }
}
