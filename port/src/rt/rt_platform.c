/*
 * rt_platform.c - the few operating system services of the Java runtime: wall-clock time in milliseconds,
 * sleeping, console output. Platform differences stay in this module. Reliability: certain.
 */
#include "jl.h"

#include <stdio.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

jlong rt_time_millis(void)
{
	struct timespec ts;
	timespec_get(&ts, TIME_UTC);
	return (jlong)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

void rt_platform_sleep(jlong ms)
{
	if (ms < 0)
		ms = 0;
#ifdef _WIN32
	Sleep((DWORD)(ms > 0x7FFFFFFF ? 0x7FFFFFFF : ms));
#else
	struct timespec ts = {(time_t)(ms / 1000), (long)(ms % 1000) * 1000000L};
	nanosleep(&ts, NULL);
#endif
}

void rt_print_utf8(int to_stderr, const char *s)
{
	FILE *f = to_stderr ? stderr : stdout;
	fputs(s, f);
}
