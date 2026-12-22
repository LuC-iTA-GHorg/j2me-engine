/*
 * rt_clock.c - wall-clock time in milliseconds (see rt_clock.h). Reliability: certain.
 */
#include "rt_clock.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

int64_t rt_time_millis(void)
{
#ifdef _WIN32
	/* 100 ns ticks since 1601 -> ms since 1970; MinGW's time.h has no TIME_UTC for timespec_get */
	FILETIME ft;
	GetSystemTimeAsFileTime(&ft);
	uint64_t ticks = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
	return (int64_t)(ticks / 10000 - 11644473600000ULL);
#else
	struct timespec ts;
	timespec_get(&ts, TIME_UTC);
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#endif
}
