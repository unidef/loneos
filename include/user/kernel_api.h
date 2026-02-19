#pragma once

int kapi_write(const char *text);
int kapi_sleep_ticks(int ticks);
int kapi_ticks(void);
int kapi_fs_write(const char *name, const char *data, int len);
int kapi_fs_read(const char *name, char *out, int max);
int kapi_driver_list(char *out, int max);
int kapi_sched_info(char *out, int max);
int kapi_swap_info(char *out, int max);
