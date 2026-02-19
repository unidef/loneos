#pragma once
#include "types.h"

typedef struct {
    uint8_t bits;
    uint16_t machine;
    uint16_t type;
    uintptr_t entry;
    uintptr_t loaded_entry;
    uint32_t image_size;
    uint16_t phnum;
    uint16_t segments;
} ElfImageInfo;

int elf_load_from_fs(const char *path, ElfImageInfo *out);
uintptr_t elf_last_entry(void);
uintptr_t elf_loaded_entry(void);
