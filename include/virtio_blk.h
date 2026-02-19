#pragma once
#include "types.h"

int virtio_blk_register_mmio(uint32_t base);
int virtio_blk_is_ready(void);
uint32_t virtio_blk_capacity_sectors(void);
int virtio_blk_read_sector(uint32_t sector, void *buf512);
int virtio_blk_write_sector(uint32_t sector, const void *buf512);
