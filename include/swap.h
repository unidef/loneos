#pragma once
#include "types.h"

#define SWAP_STACK_BYTES (10u * 1024u * 1024u)

void swap_init(void);
int swap_is_ready(void);
int swap_push_stack(uint32_t task_id, const uint8_t *data, uint32_t len);
uint32_t swap_queue_depth(void);
uint32_t swap_write_count(void);
int swap_status(char *out, int max);
