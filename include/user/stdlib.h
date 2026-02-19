#pragma once
#include "types.h"

int atoi(const char *s);
unsigned int rand_u32(void);
void srand_u32(unsigned int seed);
char *utoa(unsigned int value, char *buf, int max);
char *itoa(int value, char *buf, int max);
