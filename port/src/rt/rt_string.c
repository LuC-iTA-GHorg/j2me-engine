/*
 * rt_string.c - String objects for native code: allocation (chars in the same block), UTF-8 and modified
 * UTF-8 conversion, Java hash, equality and the intern table (string literals are interned at startup, so
 * "==" between literals and interned runtime strings behaves as in Java).
 * Source: Java SE API (String.hashCode, String.intern), JVM specification 4.4.7 (modified UTF-8). Reliability: certain.
 */
#include "jl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static jref intern_table; /* Object[] with open addressing, NULL = empty */
static jint intern_count;

jref rt_string_new(jint len)
{
	jref s = rt_alloc(&java_lang_String__class, sizeof(struct java_lang_String) + (size_t)len * sizeof(jchar));
	struct java_lang_String *str = (struct java_lang_String *)s;
	str->length = len;
	str->chars = (jchar *)(str + 1);
	return s;
}

jref rt_string_from_chars(const jchar *chars, jint len)
{
	jref s = rt_string_new(len);
	if (len)
		memcpy(RT_STR_CHARS(s), chars, (size_t)len * sizeof(jchar));
	return s;
}

/* Decodes (modified) UTF-8; returns the number of UTF-16 units, writing them to out when non-NULL. */
static jint decode_utf8(const unsigned char *p, size_t n, jchar *out)
{
	jint len = 0;
	for (size_t i = 0; i < n;) {
		uint32_t c = p[i];
		int extra = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
		if (i + (size_t)extra >= n)
			extra = 0; /* truncated sequence: keep the byte as it is */
		if (extra) {
			c &= 0x3Fu >> extra;
			for (int k = 1; k <= extra; k++)
				c = (c << 6) | (p[i + (size_t)k] & 0x3F);
		}
		i += (size_t)extra + 1;
		if (c >= 0x10000) {
			if (out) {
				out[len] = (jchar)(0xD800 + ((c - 0x10000) >> 10));
				out[len + 1] = (jchar)(0xDC00 + ((c - 0x10000) & 0x3FF));
			}
			len += 2;
		} else {
			if (out)
				out[len] = (jchar)c;
			len++;
		}
	}
	return len;
}

jref rt_string_from_mutf8(const char *s, size_t n)
{
	jint len = decode_utf8((const unsigned char *)s, n, NULL);
	jref str = rt_string_new(len);
	decode_utf8((const unsigned char *)s, n, RT_STR_CHARS(str));
	return str;
}

jref rt_string_from_utf8(const char *s)
{
	return rt_string_from_mutf8(s, strlen(s));
}

char *rt_string_to_utf8_n(jref s, size_t *size)
{
	if (!s) {
		char *r = malloc(5);
		if (!r)
			rt_fatal("out of memory (string)");
		memcpy(r, "null", 5);
		*size = 4;
		return r;
	}
	jint n = RT_STR_LEN(s);
	const jchar *c = RT_STR_CHARS(s);
	char *out = malloc((size_t)n * 3 + 1), *o = out;
	if (!out)
		rt_fatal("out of memory (string)");
	for (jint i = 0; i < n; i++) {
		uint32_t u = c[i];
		if (u >= 0xD800 && u < 0xDC00 && i + 1 < n && c[i + 1] >= 0xDC00 && c[i + 1] < 0xE000) {
			u = 0x10000 + ((u - 0xD800) << 10) + (c[++i] - 0xDC00u);
			*o++ = (char)(0xF0 | (u >> 18));
			*o++ = (char)(0x80 | ((u >> 12) & 0x3F));
		} else if (u >= 0x800) {
			*o++ = (char)(0xE0 | (u >> 12));
		} else if (u >= 0x80) {
			*o++ = (char)(0xC0 | (u >> 6));
			*o++ = (char)(0x80 | (u & 0x3F));
			continue;
		} else {
			*o++ = (char)u;
			continue;
		}
		*o++ = (char)(0x80 | ((u >> 6) & 0x3F));
		*o++ = (char)(0x80 | (u & 0x3F));
	}
	*o = 0;
	*size = (size_t)(o - out);
	return out;
}

char *rt_string_to_utf8(jref s)
{
	size_t size;
	return rt_string_to_utf8_n(s, &size);
}

jint rt_string_hash(jref s)
{
	struct java_lang_String *str = (struct java_lang_String *)s;
	if (str->hash == 0 && str->length > 0) {
		uint32_t h = 0;
		for (jint i = 0; i < str->length; i++)
			h = 31u * h + str->chars[i];
		str->hash = (jint)h;
	}
	return str->hash;
}

int rt_string_equals(jref a, jref b)
{
	if (a == b)
		return 1;
	if (!b || b->cls != &java_lang_String__class || RT_STR_LEN(a) != RT_STR_LEN(b))
		return 0;
	return memcmp(RT_STR_CHARS(a), RT_STR_CHARS(b), (size_t)RT_STR_LEN(a) * sizeof(jchar)) == 0;
}

static void intern_grow(void)
{
	jint cap = intern_table ? RT_ALEN(intern_table) * 2 : 1024;
	jref old = intern_table;
	jref fresh = rt_new_array(rt_array_of(&java_lang_Object__class), cap); /* old is still rooted */
	for (jint i = 0; old && i < RT_ALEN(old); i++) {
		jref s = RT_ADATA(old, jref)[i];
		if (!s)
			continue;
		uint32_t k = (uint32_t)rt_string_hash(s) & (uint32_t)(cap - 1);
		while (RT_ADATA(fresh, jref)[k])
			k = (k + 1) & (uint32_t)(cap - 1);
		RT_ADATA(fresh, jref)[k] = s;
	}
	intern_table = fresh;
}

jref rt_intern(jref s)
{
	static int rooted;
	if (!rooted) {
		rt_root_add(&intern_table);
		rooted = 1;
	}
	RT_NATIVE_FRAME(F, r, 1, "String.intern");
	r[0] = s;
	if (!intern_table || (intern_count + 1) * 2 > RT_ALEN(intern_table))
		intern_grow();
	uint32_t mask = (uint32_t)RT_ALEN(intern_table) - 1, k = (uint32_t)rt_string_hash(s) & mask;
	jref *slots = RT_ADATA(intern_table, jref);
	for (; slots[k]; k = (k + 1) & mask)
		if (rt_string_equals(slots[k], s)) {
			rt_leave(&F);
			return slots[k];
		}
	slots[k] = s;
	intern_count++;
	rt_leave(&F);
	return s;
}

jref rt_string_of_int(jint v, int radix)
{
	char buf[40], *p = buf + sizeof(buf) - 1;
	int64_t x = v;
	int neg = x < 0;
	if (radix < 2 || radix > 36)
		radix = 10;
	if (neg)
		x = -x;
	*p = 0;
	do {
		*--p = "0123456789abcdefghijklmnopqrstuvwxyz"[x % radix];
		x /= radix;
	} while (x);
	if (neg)
		*--p = '-';
	return rt_string_from_utf8(p);
}
