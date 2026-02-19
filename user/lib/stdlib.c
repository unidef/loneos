#include "user/stdlib.h"

static unsigned int g_rand_state = 1u;

int atoi(const char *s) {
    int sign = 1;
    int v = 0;
    if (!s) {
        return 0;
    }
    if (*s == '-') {
        sign = -1;
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        v = (v * 10) + (*s - '0');
        s++;
    }
    return sign * v;
}

void srand_u32(unsigned int seed) {
    g_rand_state = seed ? seed : 1u;
}

unsigned int rand_u32(void) {
    g_rand_state = g_rand_state * 1664525u + 1013904223u;
    return g_rand_state;
}

char *utoa(unsigned int value, char *buf, int max) {
    char tmp[16];
    int n = 0;
    int i = 0;
    if (!buf || max <= 1) {
        return buf;
    }
    if (value == 0u) {
        buf[0] = '0';
        buf[1] = 0;
        return buf;
    }
    while (value > 0u && n < (int)sizeof(tmp)) {
        tmp[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    }
    while (n > 0 && i < (max - 1)) {
        buf[i++] = tmp[--n];
    }
    buf[i] = 0;
    return buf;
}

char *itoa(int value, char *buf, int max) {
    unsigned int uv;
    int i = 0;
    if (!buf || max <= 1) {
        return buf;
    }
    if (value < 0) {
        buf[i++] = '-';
        uv = (unsigned int)(-value);
    } else {
        uv = (unsigned int)value;
    }
    if (i >= (max - 1)) {
        buf[max - 1] = 0;
        return buf;
    }
    utoa(uv, buf + i, max - i);
    return buf;
}
