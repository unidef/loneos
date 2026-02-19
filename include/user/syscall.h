#pragma once
#include "types.h"
#include "syscall_numbers.h"

#if defined(ARCH_ARM64)
static inline int syscall3(int num, long a0, long a1, long a2) {
    register long x0 asm("x0") = a0;
    register long x1 asm("x1") = a1;
    register long x2 asm("x2") = a2;
    register long x8 asm("x8") = num;
    asm volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x8) : "memory");
    return (int)x0;
}

static inline int syscall1(int num, long a0) {
    return syscall3(num, a0, 0, 0);
}

static inline int syscall2(int num, long a0, long a1) {
    return syscall3(num, a0, a1, 0);
}
#else
static inline int syscall3(int num, int a0, int a1, int a2) {
    register int r0 asm("r0") = a0;
    register int r1 asm("r1") = a1;
    register int r2 asm("r2") = a2;
    register int r7 asm("r7") = num;
    asm volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}
#endif

#if !defined(ARCH_ARM64)
static inline int syscall1(int num, int a0) {
    return syscall3(num, a0, 0, 0);
}

static inline int syscall2(int num, int a0, int a1) {
    return syscall3(num, a0, a1, 0);
}
#endif

static inline int sys_write(const char *s, int len) {
    return syscall3(SYS_WRITE, (long)s, len, 0);
}

static inline int sys_getc(void) {
    return syscall1(SYS_GETC, 0);
}

static inline int sys_sleep(int ticks) {
    return syscall1(SYS_SLEEP, ticks);
}

static inline int sys_ticks(void) {
    return syscall1(SYS_TICKS, 0);
}

static inline int sys_fs_reset(void) {
    return syscall1(SYS_FS_RESET, 0);
}

static inline int sys_fs_create(const char *name) {
    return syscall1(SYS_FS_CREATE, (long)name);
}

static inline int sys_fs_write(const char *name, const char *data, int len) {
    return syscall3(SYS_FS_WRITE, (long)name, (long)data, len);
}

static inline int sys_fs_read(const char *name, char *out, int max) {
    return syscall3(SYS_FS_READ, (long)name, (long)out, max);
}

static inline int sys_fs_list(char *out, int max) {
    return syscall2(SYS_FS_LIST, (long)out, max);
}

static inline void sys_exit(int code) {
    (void)syscall1(SYS_EXIT, code);
}

static inline int sys_driver_list(char *out, int max) {
    return syscall2(SYS_DRIVER_LIST, (long)out, max);
}

static inline int sys_sched_info(char *out, int max) {
    return syscall2(SYS_SCHED_INFO, (long)out, max);
}

static inline int sys_swap_info(char *out, int max) {
    return syscall2(SYS_SWAP_INFO, (long)out, max);
}
