#ifndef _FRAC_RV32_TIME_H
#define _FRAC_RV32_TIME_H
#include <stdint.h>

#define CLOCK_REALTIME  0
#define CLOCK_MONOTONIC 1

typedef int64_t time_t;

struct timespec {
    int64_t tv_sec;
    int32_t tv_nsec;
    int32_t _pad;
};

int clock_gettime(int clk_id, struct timespec *tp);
time_t time(time_t *tloc);

#endif
