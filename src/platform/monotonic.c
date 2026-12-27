// Use a system clock shared by successive processes. Wall-clock corrections
// must never count towards the time between two live flights.
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "platform/wall_clock.h"

#ifdef _WIN32
#include <windows.h>
#endif

int64_t monotonic_ms(void)
{
#ifdef _WIN32
    return (int64_t)GetTickCount64();
#else
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t) || t.tv_sec < 0 ||
        t.tv_sec > (INT64_MAX-999)/1000) return 0;
    return (int64_t)t.tv_sec*1000 + t.tv_nsec/1000000;
#endif
}
