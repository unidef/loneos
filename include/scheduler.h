#pragma once
#include "types.h"

void scheduler_init(void);
void scheduler_poll(void);
void scheduler_tick(uint32_t ticks);
int scheduler_status(char *out, int max);
