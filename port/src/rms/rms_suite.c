/*
 * rms_suite.c - where the record stores of the running MIDlet suite live, and how a store name becomes a file
 * name. As on a phone, record stores belong to the MIDlet suite (vendor and name from the JAR manifest):
 *   <data folder>/<MIDlet-Vendor> <MIDlet-Name>/rms/rs_<store>.rms
 * so that two games with a store called "settings" do not meet, and a new version of the same game keeps its
 * saves. The data folder is the per-user one of rms_os_data_dir (the place SDL_GetPrefPath would give,
 * without needing SDL here). Without a manifest (a test program) the suite is called "default".
 * Source: MIDP 2.0 (JSR-118), RecordStore ("a record store is accessible only to MIDlets of the same suite").
 * Reliability: certain.
 */
#include "rms.h"
#include "jio.h"

#include <stdlib.h>
#include <string.h>

static char suite_dir[1100];

/* Value of a "Key: value" line of the manifest, copied into out (trimmed); returns 1 if found. */
static int manifest_value(const char *text, size_t len, const char *key, char *out, size_t n)
{
	size_t klen = strlen(key);
	for (size_t i = 0; i < len;) {
		size_t end = i;
		while (end < len && text[end] != '\n' && text[end] != '\r')
			end++;
		if (end - i > klen + 1 && strncmp(text + i, key, klen) == 0 && text[i + klen] == ':') {
			size_t a = i + klen + 1, b = end;
			while (a < b && text[a] == ' ')
				a++;
			while (b > a && text[b - 1] == ' ')
				b--;
			if (b - a >= n)
				b = a + n - 1;
			memcpy(out, text + a, b - a);
			out[b - a] = 0;
			return 1;
		}
		while (end < len && (text[end] == '\n' || text[end] == '\r'))
			end++;
		i = end;
	}
	return 0;
}

/* Keeps letters, digits and . - _ ( ) , space; anything else (path separators, control characters) becomes _. */
static void sanitize(char *s)
{
	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;
		int ok = c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
			c == '.' || c == '-' || c == '_' || c == '(' || c == ')' || c == ' ' || c == ',';
		if (!ok)
			*s = '_';
	}
}

static void suite_name(char *out, size_t n)
{
	char vendor[128] = "", name[128] = "";
	size_t size = 0;
	uint8_t *mf = rt_resource_bytes("META-INF/MANIFEST.MF", &size);
	if (mf) {
		manifest_value((const char *)mf, size, "MIDlet-Vendor", vendor, sizeof vendor);
		manifest_value((const char *)mf, size, "MIDlet-Name", name, sizeof name);
		free(mf);
	}
	if (!vendor[0] && !name[0])
		snprintf(out, n, "default");
	else
		snprintf(out, n, "%s%s%s", vendor, vendor[0] && name[0] ? " " : "", name);
	sanitize(out);
	char *dot = out; /* a folder name must not end with a dot or space on Windows, nor start with one */
	while (*dot == '.' || *dot == ' ')
		*dot++ = '_';
	for (size_t len = strlen(out); len > 0 && (out[len - 1] == '.' || out[len - 1] == ' '); len--)
		out[len - 1] = '_';
}

void rms_suite_set_dir(const char *dir) { snprintf(suite_dir, sizeof suite_dir, "%s", dir); }

const char *rms_suite_dir(void)
{
	if (!suite_dir[0]) {
		char base[600], suite[300];
		suite_name(suite, sizeof suite);
		if (rms_os_data_dir(base, sizeof base) != 0)
			snprintf(base, sizeof base, ".j2me-data"); /* no per-user folder (unusual): next to the program */
		snprintf(suite_dir, sizeof suite_dir, "%s/%s/rms/", base, suite);
	}
	return suite_dir;
}


int rms_suite_lock(void)
{
	static int warned, cleaned;
	char path[1200];
	const char *dir = rms_suite_dir();
	snprintf(path, sizeof path, "%s.lock", dir);
	if (rms_os_mkdirs(dir) == 0 && rms_os_lock(path) == 0) {
		if (!cleaned) { /* ours alone now: temporary files of a crashed run are garbage */
			cleaned = 1;
			rms_file_clean(dir);
		}
		return 0;
	}
	if (!warned) {
		warned = 1;
		fprintf(stderr, "record stores: %s is in use by another running copy; this one will neither read nor save\n", dir);
	}
	return -1;
}
