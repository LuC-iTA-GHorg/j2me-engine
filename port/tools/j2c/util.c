/*
 * util.c - text buffer, strings, name mangling and descriptor parsing for the translator.
 * Reliability: certain (own design; descriptor grammar from the JVM specification, section 4.3).
 */
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *check(void *p)
{
	if (!p) {
		fputs("j2c: out of memory\n", stderr);
		exit(2);
	}
	return p;
}

void *xcalloc(size_t n, size_t size)
{
	return check(calloc(n ? n : 1, size));
}

void *xrealloc(void *p, size_t size)
{
	return check(realloc(p, size ? size : 1));
}

char *xstrdup(const char *s)
{
	size_t n = strlen(s) + 1;
	return memcpy(check(malloc(n)), s, n);
}

static void buf_reserve(Buf *b, size_t extra)
{
	if (b->len + extra + 1 <= b->cap)
		return;
	size_t cap = b->cap ? b->cap * 2 : 256;
	while (cap < b->len + extra + 1)
		cap *= 2;
	b->s = check(realloc(b->s, cap));
	b->cap = cap;
}

void buf_put(Buf *b, const char *s)
{
	size_t n = strlen(s);
	buf_reserve(b, n);
	memcpy(b->s + b->len, s, n + 1);
	b->len += n;
}

void buf_printf(Buf *b, const char *f, ...)
{
	va_list ap;
	va_start(ap, f);
	int n = vsnprintf(NULL, 0, f, ap);
	va_end(ap);
	buf_reserve(b, (size_t)n);
	va_start(ap, f);
	vsnprintf(b->s + b->len, (size_t)n + 1, f, ap);
	va_end(ap);
	b->len += (size_t)n;
}

void buf_free(Buf *b)
{
	free(b->s);
	memset(b, 0, sizeof(*b));
}

char *vfmt(const char *f, va_list ap)
{
	va_list again;
	va_copy(again, ap);
	int n = vsnprintf(NULL, 0, f, ap);
	char *s = check(malloc((size_t)n + 1));
	vsnprintf(s, (size_t)n + 1, f, again);
	va_end(again);
	return s;
}

char *fmt(const char *f, ...)
{
	va_list ap;
	va_start(ap, f);
	char *s = vfmt(f, ap);
	va_end(ap);
	return s;
}

static void mangle_into(Buf *b, const char *s)
{
	char tmp[8];
	for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
		unsigned c = *p;
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
			tmp[0] = (char)c;
			tmp[1] = 0;
			buf_put(b, tmp);
		} else if (c == '/') {
			buf_put(b, "_");
		} else {
			const char *esc = c == '_' ? "_1" : c == ';' ? "_2" : c == '[' ? "_3" : c == '$' ? "_4" : NULL;
			if (esc) {
				buf_put(b, esc);
			} else {
				snprintf(tmp, sizeof(tmp), "_0%04x", c);
				buf_put(b, tmp);
			}
		}
	}
}

static const char **jar_own;  /* classes of the JAR named in a platform package: see mangle_jar_own */
static int njar_own;

void mangle_jar_own(const char *javaname)
{
	jar_own = xrealloc(jar_own, (size_t)(njar_own + 1) * sizeof(char *));
	jar_own[njar_own++] = javaname;
}

char *mangle(const char *javaname)
{
	if (strcmp(javaname, "<init>") == 0)
		return xstrdup("_init");
	if (strcmp(javaname, "<clinit>") == 0)
		return xstrdup("_clinit");
	Buf b = {0};
	buf_put(&b, "");
	for (int i = 0; i < njar_own; i++)
		if (strcmp(jar_own[i], javaname) == 0)
			buf_put(&b, "j2c_jar_");
	mangle_into(&b, javaname);
	return b.s;
}

char *mangle_method(const char *cls, const char *name, const char *desc)
{
	char *mc = mangle(cls), *mn = mangle(name);
	Buf b = {0};
	buf_printf(&b, "%s_%s__", mc, mn);
	const char *end = strchr(desc, ')');
	char *args = xstrdup(desc + 1);
	args[end ? (size_t)(end - desc - 1) : 0] = 0;
	mangle_into(&b, args);
	free(args);
	free(mc);
	free(mn);
	return b.s;
}

char desc_kind(const char *d)
{
	switch (*d) {
	case 'Z': case 'B': case 'C': case 'S': case 'I':
		return 'I';
	case 'J': case 'F': case 'D': case 'V':
		return *d;
	default:
		return 'A';
	}
}

/* Skips one field descriptor. */
static const char *skip_type(const char *d)
{
	while (*d == '[')
		d++;
	if (*d == 'L') {
		const char *e = strchr(d, ';');
		return e ? e + 1 : d + strlen(d);
	}
	return *d ? d + 1 : d;
}

int desc_args(const char *desc, char *kinds, int max, char *ret)
{
	const char *d = desc + 1;
	int n = 0;
	while (*d && *d != ')') {
		if (n < max)
			kinds[n] = desc_kind(d);
		n++;
		d = skip_type(d);
	}
	if (ret)
		*ret = *d == ')' ? desc_kind(d + 1) : 'V';
	return n;
}

int desc_arg_words(const char *desc)
{
	char kinds[256];
	int n = desc_args(desc, kinds, 256, NULL), w = 0;
	for (int i = 0; i < n; i++)
		w += (kinds[i] == 'J' || kinds[i] == 'D') ? 2 : 1;
	return w;
}

const char *ctype(char kind)
{
	switch (kind) {
	case 'I': return "jint";
	case 'J': return "jlong";
	case 'F': return "jfloat";
	case 'D': return "jdouble";
	case 'V': return "void";
	default: return "jref";
	}
}

char *c_string(const char *s)
{
	Buf b = {0};
	buf_put(&b, "\"");
	for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
		if (*p == '"' || *p == '\\')
			buf_printf(&b, "\\%c", *p);
		else if (*p >= 32 && *p < 127 && *p != '?')
			buf_printf(&b, "%c", *p);
		else
			buf_printf(&b, "\\%03o", *p);
	}
	buf_put(&b, "\"");
	return b.s;
}

char *comment_text(const char *s, size_t max)
{
	Buf b = {0};
	buf_put(&b, "");
	for (const unsigned char *p = (const unsigned char *)s; *p && b.len < max; p++) {
		if (*p == '*' && p[1] == '/')
			buf_put(&b, "*_");
		else if (*p < 32 || *p >= 127)
			buf_put(&b, "~");
		else
			buf_printf(&b, "%c", *p);
	}
	if (*s && strlen(s) > max)
		buf_put(&b, "...");
	return b.s;
}
