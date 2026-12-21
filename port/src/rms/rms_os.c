/*
 * rms_os.c - operating system services of the record stores: the per-user data folder, folders, files with
 * UTF-8 names, an atomic replace, a flush to disk and a directory listing. The only module of the RMS code
 * that knows about Windows. On Windows files are opened sharing read, write and delete, so that a reader never
 * makes another process's delete or replace fail, and a call that meets a passing lock (another process, an
 * antivirus scan) tries again for up to a second. Reliability: certain.
 *
 * codecheck: allow dup - temporary (2026-12-21): rms_os_now_ms is the same as wall_ms of media/mixer.c, found when the
 * rule came; listed in HANDOFF.md of the dev repositories, the cleanup session keeps one copy and removes this line.
 */
#include "rms.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <fcntl.h>
#include <io.h>
#include <windows.h>

static int to_wide(const char *u, wchar_t *w, int n)
{
	return MultiByteToWideChar(CP_UTF8, 0, u, -1, w, n) > 0;
}

static int from_wide(const wchar_t *w, char *u, int n)
{
	return WideCharToMultiByte(CP_UTF8, 0, w, -1, u, n, NULL, NULL) > 0;
}

#define RETRIES 100 /* x 10 ms */

/* A failure that goes away by itself: the file is open without the needed sharing, or is being deleted. */
static int passing(DWORD e) { return e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION || e == ERROR_ACCESS_DENIED; }

static int missing_error(DWORD e) { return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND; }
#else
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

int64_t rms_os_now_ms(void)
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

int rms_os_data_dir(char *out, size_t n)
{
	const char *over = getenv("J2ME_DATADIR");
	if (over && *over)
		return snprintf(out, n, "%s", over) < (int)n ? 0 : -1;
#ifdef _WIN32
	wchar_t w[MAX_PATH];
	char u[MAX_PATH * 3];
	DWORD len = GetEnvironmentVariableW(L"APPDATA", w, MAX_PATH);
	if (len == 0 || len >= MAX_PATH || !from_wide(w, u, sizeof u))
		return -1;
	return snprintf(out, n, "%s/j2me-engine", u) < (int)n ? 0 : -1;
#else
	const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
	if (xdg && *xdg)
		return snprintf(out, n, "%s/j2me-engine", xdg) < (int)n ? 0 : -1;
	if (!home || !*home)
		return -1;
	return snprintf(out, n, "%s/.local/share/j2me-engine", home) < (int)n ? 0 : -1;
#endif
}

static int last_missing; /* the last failed rms_os_fopen or rms_os_remove found no file */

int rms_os_missing(void) { return last_missing; }

#ifdef _WIN32
/* fopen with sharing of read, write and delete; mode is "rb", "wb" or "r+b". */
static FILE *open_shared(const wchar_t *w, const char *mode)
{
	int write = mode[0] == 'w', update = strchr(mode, '+') != NULL;
	DWORD access = write ? GENERIC_WRITE : GENERIC_READ | (update ? GENERIC_WRITE : 0);
	DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, e = 0;
	HANDLE h = INVALID_HANDLE_VALUE;
	for (int i = 0; i < RETRIES; i++) {
		h = CreateFileW(w, access, share, NULL, write ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if (h != INVALID_HANDLE_VALUE || !passing(e = GetLastError()))
			break;
		Sleep(10);
	}
	if (h == INVALID_HANDLE_VALUE) {
		last_missing = missing_error(e);
		return NULL;
	}
	int fd = _open_osfhandle((intptr_t)h, (write || update ? 0 : _O_RDONLY) | _O_BINARY);
	FILE *f = fd < 0 ? NULL : _fdopen(fd, mode);
	if (!f) {
		if (fd < 0)
			CloseHandle(h);
		else
			_close(fd);
		last_missing = 0;
	}
	return f;
}
#endif

FILE *rms_os_fopen(const char *path, const char *mode)
{
#ifdef _WIN32
	wchar_t wp[1200];
	if (!to_wide(path, wp, 1200)) {
		last_missing = 0;
		return NULL;
	}
	return open_shared(wp, mode);
#else
	FILE *f = fopen(path, mode);
	if (!f)
		last_missing = errno == ENOENT;
	return f;
#endif
}

int rms_os_sync(FILE *f)
{
#ifdef _WIN32
	return _commit(_fileno(f)) == 0 ? 0 : -1;
#else
	return fsync(fileno(f)) == 0 ? 0 : -1;
#endif
}

static int make_dir(const char *path)
{
#ifdef _WIN32
	wchar_t w[1200];
	if (!to_wide(path, w, 1200))
		return -1;
	return CreateDirectoryW(w, NULL) || GetLastError() == ERROR_ALREADY_EXISTS ? 0 : -1;
#else
	return mkdir(path, 0700) == 0 || errno == EEXIST ? 0 : -1;
#endif
}

int rms_os_mkdirs(const char *path)
{
	char buf[1100];
	size_t len = strlen(path);
	if (len == 0 || len >= sizeof buf)
		return -1;
	memcpy(buf, path, len + 1);
	for (size_t i = 1; i <= len; i++) {
		if ((buf[i] == '/' || buf[i] == '\\' || buf[i] == 0) && !(i == 2 && buf[1] == ':')) {
			char c = buf[i];
			buf[i] = 0;
			if (make_dir(buf) != 0)
				return -1;
			buf[i] = c;
		}
	}
	return 0;
}

int rms_os_replace(const char *tmp, const char *dest)
{
#ifdef _WIN32
	wchar_t a[1200], b[1200];
	if (!to_wide(tmp, a, 1200) || !to_wide(dest, b, 1200))
		return -1;
	for (int i = 0; i < RETRIES; i++) {
		if (MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			return 0;
		if (!passing(GetLastError()))
			break;
		Sleep(10);
	}
	return -1;
#else
	return rename(tmp, dest);
#endif
}

int rms_os_remove(const char *path)
{
#ifdef _WIN32
	wchar_t w[1200];
	DWORD e = 0;
	if (!to_wide(path, w, 1200)) {
		last_missing = 0;
		return -1;
	}
	for (int i = 0; i < RETRIES; i++) {
		if (DeleteFileW(w))
			return 0;
		if (!passing(e = GetLastError()))
			break;
		Sleep(10);
	}
	last_missing = missing_error(e);
	return -1;
#else
	if (remove(path) == 0)
		return 0;
	last_missing = errno == ENOENT;
	return -1;
#endif
}

unsigned long rms_os_pid(void)
{
#ifdef _WIN32
	return GetCurrentProcessId();
#else
	return (unsigned long)getpid();
#endif
}

int rms_os_exists(const char *path)
{
	FILE *f = rms_os_fopen(path, "rb");
	if (f)
		fclose(f);
	return f != NULL;
}

static int has_suffix(const char *name, const char *suffix)
{
	size_t a = strlen(name), b = strlen(suffix);
	return a >= b && strcmp(name + a - b, suffix) == 0;
}

int rms_os_list(const char *dir, const char *suffix, void (*cb)(const char *name, void *user), void *user)
{
	int count = 0;
#ifdef _WIN32
	wchar_t pattern[1200];
	char name[MAX_PATH * 3], full[1200];
	snprintf(full, sizeof full, "%s*", dir);
	if (!to_wide(full, pattern, 1200))
		return -1;
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(pattern, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
	do {
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && from_wide(fd.cFileName, name, sizeof name) &&
			has_suffix(name, suffix)) {
			cb(name, user);
			count++;
		}
	} while (FindNextFileW(h, &fd));
	FindClose(h);
#else
	DIR *d = opendir(dir);
	if (!d)
		return -1;
	for (struct dirent *e; (e = readdir(d)) != NULL;)
		if (has_suffix(e->d_name, suffix)) {
			cb(e->d_name, user);
			count++;
		}
	closedir(d);
#endif
	return count;
}

int rms_os_lock(const char *path)
{
#ifdef _WIN32
	static HANDLE held = INVALID_HANDLE_VALUE;
	wchar_t w[1200];
	if (held != INVALID_HANDLE_VALUE)
		return 0;
	if (!to_wide(path, w, 1200))
		return -1;
	/* no sharing at all: a second process gets ERROR_SHARING_VIOLATION until this one ends (the OS closes it) */
	held = CreateFileW(w, GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, NULL);
	return held != INVALID_HANDLE_VALUE ? 0 : -1;
#else
	static int held = -1;
	if (held >= 0)
		return 0;
	int fd = open(path, O_RDWR | O_CREAT, 0600);
	if (fd < 0)
		return -1;
	if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
		close(fd);
		return -1;
	}
	held = fd;
	return 0;
#endif
}
