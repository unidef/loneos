#pragma once
#include "types.h"

void fs_init(void);
int fs_reset(void);
int fs_create(const char *name);
int fs_write(const char *name, const char *data, int len);
int fs_read(const char *name, char *out, int max);
int fs_read_at(const char *name, char *out, int max, int offset);
int fs_size(const char *name);
int fs_list(char *out, int max);
