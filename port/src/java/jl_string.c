/*
 * jl_string.c - java.lang.String: constructors, access, search, comparison.
 * Source: CLDC 1.1 API. Reliability: certain. Byte arrays are decoded as UTF-8 (the default encoding of
 * current Java SE, used to compare the tests); transformations and valueOf are in jl_string2.c.
 */
#include "jl.h"

#include <stdio.h>
#include <string.h>

#define LEN(s) RT_STR_LEN(s)
#define CH(s) RT_STR_CHARS(s)

static void set_chars(jref self, const jchar *c, jint n)
{
	/* `new String(...)` allocates the plain struct: the chars go in a separate char[] (field value) */
	struct java_lang_String *s = (struct java_lang_String *)self;
	s->length = 0;
	s->hash = 0;
	if (n) {
		jref arr = rt_new_array(rt_array_of(&rt_prim_C), n);
		memcpy(RT_ADATA(arr, jchar), c, (size_t)n * sizeof(jchar));
		s->value = arr;
		s->chars = RT_ADATA(arr, jchar);
		s->length = n;
	}
}

int jl_string_index_check(jref s, jint begin, jint end)
{
	if (begin < 0 || end > LEN(s) || begin > end) {
		char msg[80];
		snprintf(msg, sizeof(msg), "begin %d, end %d, length %d", begin, end, LEN(s));
		rt_throw_new(&java_lang_StringIndexOutOfBoundsException__class, msg);
		return 1;
	}
	return 0;
}

void java_lang_String__init__(jref self)
{
	set_chars(self, NULL, 0);
}

void java_lang_String__init__Ljava_lang_String_2(jref self, jref other)
{
	if (!rt_nchk(other))
		set_chars(self, CH(other), LEN(other));
}

void java_lang_String__init___3CII(jref self, jref arr, jint off, jint n)
{
	if (rt_nchk(arr))
		return;
	if (off < 0 || n < 0 || off > RT_ALEN(arr) - n) {
		rt_throw_aioobe(off < 0 ? off : off + n, RT_ALEN(arr));
		return;
	}
	set_chars(self, RT_ADATA(arr, jchar) + off, n);
}

void java_lang_String__init___3C(jref self, jref arr)
{
	if (!rt_nchk(arr))
		java_lang_String__init___3CII(self, arr, 0, RT_ALEN(arr));
}

void java_lang_String__init___3BII(jref self, jref arr, jint off, jint n)
{
	if (rt_nchk(arr))
		return;
	if (off < 0 || n < 0 || off > RT_ALEN(arr) - n) {
		rt_throw_aioobe(off < 0 ? off : off + n, RT_ALEN(arr));
		return;
	}
	RT_NATIVE_FRAME(F, r, 1, "String.<init>([BII)V");
	r[0] = rt_string_from_mutf8((const char *)RT_ADATA(arr, int8_t) + off, (size_t)n);
	set_chars(self, CH(r[0]), LEN(r[0]));
	rt_leave(&F);
}

void java_lang_String__init___3B(jref self, jref arr)
{
	if (!rt_nchk(arr))
		java_lang_String__init___3BII(self, arr, 0, RT_ALEN(arr));
}

jint java_lang_String_length__(jref self)
{
	return LEN(self);
}

jint java_lang_String_charAt__I(jref self, jint i)
{
	if (i < 0 || i >= LEN(self)) {
		char msg[64];
		snprintf(msg, sizeof(msg), "Index %d out of bounds for length %d", i, LEN(self));
		rt_throw_new(&java_lang_StringIndexOutOfBoundsException__class, msg);
		return 0;
	}
	return CH(self)[i];
}

jint java_lang_String_equals__Ljava_lang_Object_2(jref self, jref o)
{
	return o && rt_string_equals(self, o);
}

jint java_lang_String_hashCode__(jref self)
{
	return rt_string_hash(self);
}

jint java_lang_String_indexOf__II(jref self, jint ch, jint from)
{
	if (from < 0)
		from = 0;
	for (jint i = from; i < LEN(self); i++)
		if (CH(self)[i] == ch)
			return i;
	return -1;
}

jint java_lang_String_indexOf__I(jref self, jint ch)
{
	return java_lang_String_indexOf__II(self, ch, 0);
}

jint java_lang_String_lastIndexOf__II(jref self, jint ch, jint from)
{
	if (from >= LEN(self))
		from = LEN(self) - 1;
	for (jint i = from; i >= 0; i--)
		if (CH(self)[i] == ch)
			return i;
	return -1;
}

jint java_lang_String_lastIndexOf__I(jref self, jint ch)
{
	return java_lang_String_lastIndexOf__II(self, ch, LEN(self) - 1);
}

static int region_matches(jref s, jint at, jref sub)
{
	return at >= 0 && at <= LEN(s) - LEN(sub) && memcmp(CH(s) + at, CH(sub), (size_t)LEN(sub) * sizeof(jchar)) == 0;
}

jint java_lang_String_indexOf__Ljava_lang_String_2I(jref self, jref sub, jint from)
{
	if (rt_nchk(sub))
		return 0;
	if (from < 0)
		from = 0;
	for (jint i = from; i <= LEN(self) - LEN(sub); i++)
		if (region_matches(self, i, sub))
			return i;
	return -1;
}

jint java_lang_String_indexOf__Ljava_lang_String_2(jref self, jref sub)
{
	return java_lang_String_indexOf__Ljava_lang_String_2I(self, sub, 0);
}

jint java_lang_String_startsWith__Ljava_lang_String_2I(jref self, jref prefix, jint at)
{
	return rt_nchk(prefix) ? 0 : region_matches(self, at, prefix);
}

jint java_lang_String_startsWith__Ljava_lang_String_2(jref self, jref prefix)
{
	return java_lang_String_startsWith__Ljava_lang_String_2I(self, prefix, 0);
}

jint java_lang_String_endsWith__Ljava_lang_String_2(jref self, jref suffix)
{
	return rt_nchk(suffix) ? 0 : region_matches(self, LEN(self) - LEN(suffix), suffix);
}

jint java_lang_String_compareTo__Ljava_lang_String_2(jref self, jref o)
{
	if (rt_nchk(o))
		return 0;
	jint n = LEN(self) < LEN(o) ? LEN(self) : LEN(o);
	for (jint i = 0; i < n; i++)
		if (CH(self)[i] != CH(o)[i])
			return (jint)CH(self)[i] - (jint)CH(o)[i];
	return LEN(self) - LEN(o);
}

static jint fold(jint c)
{
	return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

jint java_lang_String_equalsIgnoreCase__Ljava_lang_String_2(jref self, jref o)
{
	if (!o || LEN(o) != LEN(self))
		return 0;
	for (jint i = 0; i < LEN(self); i++)
		if (fold(CH(self)[i]) != fold(CH(o)[i]))
			return 0;
	return 1;
}
