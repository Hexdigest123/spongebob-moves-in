#ifndef TOWN_WALL_CLOCK_H
#define TOWN_WALL_CLOCK_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

int64_t monotonic_ms(void); // Zero if unavailable.

#if defined(__MINGW32__) && !defined(TIME_UTC)
#include <sys/time.h>
#endif

static inline bool wall_time(struct timespec *now)
{
#if defined(__MINGW32__) && !defined(TIME_UTC)
    // Older MinGW targets use MSVCRT, which lacks C11 timespec_get.
    struct timeval tv;
    if (gettimeofday(&tv, NULL) != 0) return false;
    now->tv_sec = tv.tv_sec;
    now->tv_nsec = tv.tv_usec * 1000L;
    return true;
#else
    return timespec_get(now, TIME_UTC) == TIME_UTC;
#endif
}

#endif
