#pragma once

int driver_sdk_log(const char *text);
int driver_sdk_sleep(int ticks);
int driver_sdk_list(char *out, int max);
int driver_sdk_sched(char *out, int max);
int driver_sdk_swap(char *out, int max);
