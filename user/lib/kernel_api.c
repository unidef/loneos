#include "user/kernel_api.h"
#include "user/syscall.h"
#include "user/string.h"

int kapi_write(const char *text) {
    if (!text) {
        return -1;
    }
    return sys_write(text, (int)strlen(text));
}

int kapi_sleep_ticks(int ticks) {
    return sys_sleep(ticks);
}

int kapi_ticks(void) {
    return sys_ticks();
}

int kapi_fs_write(const char *name, const char *data, int len) {
    return sys_fs_write(name, data, len);
}

int kapi_fs_read(const char *name, char *out, int max) {
    return sys_fs_read(name, out, max);
}

int kapi_driver_list(char *out, int max) {
    return sys_driver_list(out, max);
}

int kapi_sched_info(char *out, int max) {
    return sys_sched_info(out, max);
}

int kapi_swap_info(char *out, int max) {
    return sys_swap_info(out, max);
}
