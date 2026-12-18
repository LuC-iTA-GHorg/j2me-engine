/*
 * rt_platform.c - the few operating system services of the Java runtime: wall-clock time in milliseconds,
 * sleeping, the JAR next to the executable, console output. Platform differences stay in this module. Reliability: certain.
 */
#include "jl.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

jlong rt_time_millis(void)
{
#ifdef _WIN32
	/* 100 ns ticks since 1601 -> ms since 1970; MinGW's time.h has no TIME_UTC for timespec_get */
	FILETIME ft;
	GetSystemTimeAsFileTime(&ft);
	uint64_t ticks = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
	return (jlong)(ticks / 10000 - 11644473600000ULL);
#else
	struct timespec ts;
	timespec_get(&ts, TIME_UTC);
	return (jlong)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#endif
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

int rt_platform_find_jar(char *path, size_t size)
{
#ifdef _WIN32
	char exe[MAX_PATH];
	DWORD n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe);
	if (n == 0 || n >= sizeof exe)
		return -1;
	char *slash = strrchr(exe, '\\');
	if (!slash)
		return -1;
	slash[1] = '\0';
	char pattern[MAX_PATH + 8];
	snprintf(pattern, sizeof pattern, "%s*.jar", exe);
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(pattern, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return -1;
	FindClose(h);
	return snprintf(path, size, "%s%s", exe, fd.cFileName) < (int)size ? 0 : -1;
#else
	(void)path;
	(void)size;
	return -1;
#endif
}

void rt_print_utf8(int to_stderr, const char *s)
{
	FILE *f = to_stderr ? stderr : stdout;
	fputs(s, f);
}
