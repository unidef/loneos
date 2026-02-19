#pragma once
#include "types.h"

void smp_init(void);
void smp_report(void);
void smp_secondary_main(uint64_t core_id);

uint32_t smp_online_count(void);

extern volatile uint64_t g_smp_release_mask;
