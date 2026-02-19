#pragma once
#include "types.h"

void timer_init(uint32_t ticks);
void timer_clear_irq(void);
uint32_t timer_get_ticks(void);
