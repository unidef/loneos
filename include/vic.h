#pragma once
#include "types.h"

void vic_enable_irq(uint32_t irq);
uint32_t vic_irq_status(void);
void vic_acknowledge(void);
