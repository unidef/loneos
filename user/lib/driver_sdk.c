#include "user/driver_sdk.h"
#include "user/kernel_api.h"
#include "user/syscall.h"

int driver_sdk_log(const char *text) {
    return kapi_write(text);
}

int driver_sdk_sleep(int ticks) {
    return kapi_sleep_ticks(ticks);
}

int driver_sdk_list(char *out, int max) {
    return kapi_driver_list(out, max);
}

int driver_sdk_sched(char *out, int max) {
    return sys_sched_info(out, max);
}

int driver_sdk_swap(char *out, int max) {
    return sys_swap_info(out, max);
}
