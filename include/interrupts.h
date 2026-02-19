#pragma once
#include "types.h"

void interrupts_enable(void);
void c_irq_handler(void);
int c_syscall_handler(int a0, int a1, int a2, int sysno);
