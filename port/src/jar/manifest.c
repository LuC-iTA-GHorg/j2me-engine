/*
 * manifest.c - main attributes of a JAR manifest. See manifest.h.
 * Source: JAR File Specification, MIDP 2.0 (attributes of a MIDlet suite). Reliability: certain.
 */
#include "manifest.h"

#include <string.h>

static size_t line_end(const char *m, size_t size, size_t i)
{
	while (i < size && m[i] != '\r' && m[i] != '\n')
		i++;
	return i;
}

static size_t next_line(const char *m, size_t size, size_t i)
{
	if (i < size && m[i] == '\r')
		i++;
	if (i < size && m[i] == '\n')
		i++;
	return i;
}

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

static int key_at(const char *m, size_t at, size_t end, const char *key, size_t klen)
{
	if (end - at <= klen || m[at + klen] != ':')
		return 0;
	for (size_t k = 0; k < klen; k++)
		if (lower((unsigned char)m[at + k]) != lower((unsigned char)key[k]))
			return 0;
	return 1;
}

static int trimmed(char *out, size_t n)
{
	size_t a = 0;
	while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '\t'))
		n--;
	while (a < n && (out[a] == ' ' || out[a] == '\t'))
		a++;
	memmove(out, out + a, n - a);
	out[n - a] = 0;
	return (int)(n - a);
}

int manifest_value(const char *mf, size_t size, const char *key, char *out, size_t cap)
{
	size_t klen = strlen(key), i = 0;
	if (!mf || cap == 0)
		return -1;
	while (i < size) {
		size_t e = line_end(mf, size, i);
		if (key_at(mf, i, e, key, klen)) {
			size_t n = 0, a = i + klen + 1;
			for (;;) {
				for (; a < e; a++)
					if (n + 1 < cap)
						out[n++] = mf[a];
				a = next_line(mf, size, e);
				if (a >= size || mf[a] != ' ')
					break;
				a++;
				e = line_end(mf, size, a);
			}
			return trimmed(out, n);
		}
		i = next_line(mf, size, e);
	}
	return -1;
}

int manifest_icon(const char *mf, size_t size, char *out, size_t cap)
{
	char v[512];
	int n = manifest_value(mf, size, "MIDlet-Icon", v, sizeof v);
	if (n <= 0) {
		char *a, *b;
		if (manifest_value(mf, size, "MIDlet-1", v, sizeof v) < 0 || !(a = strchr(v, ',')))
			return -1;
		b = strchr(a + 1, ',');
		if (b)
			*b = 0;
		memmove(v, a + 1, strlen(a + 1) + 1);
		n = trimmed(v, strlen(v));
	}
	char *p = v;
	while (*p == '/')
		p++;
	if (!*p || cap == 0)
		return -1;
	size_t len = strlen(p) < cap - 1 ? strlen(p) : cap - 1;
	memcpy(out, p, len);
	out[len] = 0;
	return n > 0 ? (int)len : -1;
}
