#pragma once
#include "types.h"

typedef struct KernelDriver {
    const char *name;
    int (*probe)(void);
    void (*irq)(void);
} KernelDriver;

void driver_init_registry(void);
int driver_register(const KernelDriver *driver);
void driver_register_builtin(void);
int driver_probe_all(void);
int driver_list(char *out, int max);
