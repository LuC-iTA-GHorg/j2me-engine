/*
 * jl_buffer.c - java.lang.StringBuffer (the methods of CLDC 1.1), a growable char[] (capacity doubling).
 * Source: CLDC 1.1 API (getChars: StringIndexOutOfBoundsException for a bad source range). Reliability: certain.
 */
#include "jl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SB(o) ((struct java_lang_StringBuffer *)(o))

/* Makes room for extra chars; self must be reachable from a frame (it is: the caller holds it). */
static int ensure(jref self, jint extra)
{
	jint need = SB(self)->count + extra;
	jint cap = SB(self)->value ? RT_ALEN(SB(self)->value) : 0;
	if (need <= cap)
		return 0;
	jint ncap = cap * 2 + 2 > need ? cap * 2 + 2 : need;
	jref arr = rt_new_array(rt_array_of(&rt_prim_C), ncap);
	if (!arr)
		return 1;
	if (SB(self)->count)
		memcpy(RT_ADATA(arr, jchar), RT_ADATA(SB(self)->value, jchar), (size_t)SB(self)->count * sizeof(jchar));
	SB(self)->value = arr;
	return 0;
}

static jref append_chars(jref self, const jchar *c, jint n)
{
	if (ensure(self, n))
		return NULL;
	memcpy(RT_ADATA(SB(self)->value, jchar) + SB(self)->count, c, (size_t)n * sizeof(jchar));
	SB(self)->count += n;
	return self;
}

static jref append_ascii(jref self, const char *s)
{
	jchar tmp[64];
	jint n = 0;
	for (; s[n] && n < 64; n++)
		tmp[n] = (jchar)(unsigned char)s[n];
	return append_chars(self, tmp, n);
}

/* Constructors: a char[] of exactly the initial capacity (capacity() must return it, even 0 or 1). */
static int initial(jref self, jint cap)
{
	SB(self)->value = rt_new_array(rt_array_of(&rt_prim_C), cap);
	return SB(self)->value == NULL;
}

void java_lang_StringBuffer__init__(jref self)
{
	initial(self, 16);
}

void java_lang_StringBuffer__init__I(jref self, jint cap)
{
	initial(self, cap); /* NegativeArraySizeException for cap < 0 */
}

void java_lang_StringBuffer__init__Ljava_lang_String_2(jref self, jref s)
{
	if (!rt_nchk(s) && !initial(self, RT_STR_LEN(s) + 16)) {
		/* s is held by the caller's frame */
		append_chars(self, RT_STR_CHARS(s), RT_STR_LEN(s));
	}
}

jref java_lang_StringBuffer_append__Ljava_lang_String_2(jref self, jref s)
{
	if (!s)
		return append_ascii(self, "null");
	if (ensure(self, RT_STR_LEN(s)))
		return NULL;
	return append_chars(self, RT_STR_CHARS(s), RT_STR_LEN(s));
}

jref java_lang_StringBuffer_append__Ljava_lang_Object_2(jref self, jref o)
{
	RT_NATIVE_FRAME(F, r, 1, "StringBuffer.append(Object)");
	r[0] = o ? ((jref(*)(jref))rt_find_method(o->cls, "toString", "()Ljava/lang/String;"))(o) : NULL;
	jref res = rt_exc ? NULL : java_lang_StringBuffer_append__Ljava_lang_String_2(self, r[0]);
	rt_leave(&F);
	return res;
}

jref java_lang_StringBuffer_append__C(jref self, jint c)
{
	jchar ch = (jchar)c;
	return append_chars(self, &ch, 1);
}

jref java_lang_StringBuffer_append__I(jref self, jint v)
{
	char buf[16];
	snprintf(buf, sizeof(buf), "%d", v);
	return append_ascii(self, buf);
}

jref java_lang_StringBuffer_append__J(jref self, jlong v)
{
	char buf[32];
	snprintf(buf, sizeof(buf), "%lld", (long long)v);
	return append_ascii(self, buf);
}

jref java_lang_StringBuffer_append__Z(jref self, jint b)
{
	return append_ascii(self, b ? "true" : "false");
}

jref java_lang_StringBuffer_append___3C(jref self, jref a)
{
	return rt_nchk(a) ? NULL : append_chars(self, RT_ADATA(a, jchar), RT_ALEN(a));
}

static int check_index(jref self, jint i, jint limit)
{
	if (i >= 0 && i < limit)
		return 0;
	char msg[64];
	snprintf(msg, sizeof(msg), "index %d,length %d", i, SB(self)->count);
	rt_throw_new(&java_lang_StringIndexOutOfBoundsException__class, msg);
	return 1;
}

jint java_lang_StringBuffer_length__(jref self)
{
	return SB(self)->count;
}

jint java_lang_StringBuffer_capacity__(jref self)
{
	return RT_ALEN(SB(self)->value);
}

void java_lang_StringBuffer_getChars__II_3CI(jref self, jint begin, jint end, jref dst, jint at)
{
	if (begin < 0 || begin > end || end > SB(self)->count) {
		rt_throw_new(&java_lang_StringIndexOutOfBoundsException__class, "getChars range");
		return;
	}
	if (rt_nchk(dst))
		return;
	if (at < 0 || at > RT_ALEN(dst) - (end - begin)) {
		rt_throw_new(&java_lang_ArrayIndexOutOfBoundsException__class, "getChars destination");
		return;
	}
	memmove(RT_ADATA(dst, jchar) + at, RT_ADATA(SB(self)->value, jchar) + begin, (size_t)(end - begin) * sizeof(jchar));
}

jint java_lang_StringBuffer_charAt__I(jref self, jint i)
{
	return check_index(self, i, SB(self)->count) ? 0 : RT_ADATA(SB(self)->value, jchar)[i];
}

void java_lang_StringBuffer_setCharAt__IC(jref self, jint i, jint c)
{
	if (!check_index(self, i, SB(self)->count))
		RT_ADATA(SB(self)->value, jchar)[i] = (jchar)c;
}

jref java_lang_StringBuffer_deleteCharAt__I(jref self, jint i)
{
	if (check_index(self, i, SB(self)->count))
		return NULL;
	jchar *c = RT_ADATA(SB(self)->value, jchar);
	memmove(c + i, c + i + 1, (size_t)(SB(self)->count - i - 1) * sizeof(jchar));
	SB(self)->count--;
	return self;
}

jref java_lang_StringBuffer_insert__IC(jref self, jint at, jint ch)
{
	if (at != SB(self)->count && check_index(self, at, SB(self)->count))
		return NULL;
	if (ensure(self, 1))
		return NULL;
	jchar *c = RT_ADATA(SB(self)->value, jchar);
	memmove(c + at + 1, c + at, (size_t)(SB(self)->count - at) * sizeof(jchar));
	c[at] = (jchar)ch;
	SB(self)->count++;
	return self;
}

void java_lang_StringBuffer_setLength__I(jref self, jint n)
{
	if (n < 0 || ensure(self, n - SB(self)->count > 0 ? n - SB(self)->count : 0)) {
		if (n < 0)
			check_index(self, n, 0);
		return;
	}
	if (n > SB(self)->count)
		memset(RT_ADATA(SB(self)->value, jchar) + SB(self)->count, 0, (size_t)(n - SB(self)->count) * sizeof(jchar));
	SB(self)->count = n;
}

jref java_lang_StringBuffer_reverse__(jref self)
{
	jchar *c = SB(self)->value ? RT_ADATA(SB(self)->value, jchar) : NULL;
	for (jint i = 0, j = SB(self)->count - 1; i < j; i++, j--) {
		jchar t = c[i];
		c[i] = c[j];
		c[j] = t;
	}
	return self;
}

jref java_lang_StringBuffer_toString__(jref self)
{
	return rt_string_from_chars(SB(self)->value ? RT_ADATA(SB(self)->value, jchar) : NULL, SB(self)->count);
}

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod sb_methods[] = {
	M("append", "(Ljava/lang/String;)Ljava/lang/StringBuffer;", java_lang_StringBuffer_append__Ljava_lang_String_2),
	M("append", "(Ljava/lang/Object;)Ljava/lang/StringBuffer;", java_lang_StringBuffer_append__Ljava_lang_Object_2),
	M("append", "(C)Ljava/lang/StringBuffer;", java_lang_StringBuffer_append__C),
	M("append", "(I)Ljava/lang/StringBuffer;", java_lang_StringBuffer_append__I),
	M("append", "(J)Ljava/lang/StringBuffer;", java_lang_StringBuffer_append__J),
	M("append", "(Z)Ljava/lang/StringBuffer;", java_lang_StringBuffer_append__Z),
	M("append", "([C)Ljava/lang/StringBuffer;", java_lang_StringBuffer_append___3C),
	M("length", "()I", java_lang_StringBuffer_length__),
	M("capacity", "()I", java_lang_StringBuffer_capacity__),
	M("getChars", "(II[CI)V", java_lang_StringBuffer_getChars__II_3CI),
	M("charAt", "(I)C", java_lang_StringBuffer_charAt__I),
	M("setCharAt", "(IC)V", java_lang_StringBuffer_setCharAt__IC),
	M("deleteCharAt", "(I)Ljava/lang/StringBuffer;", java_lang_StringBuffer_deleteCharAt__I),
	M("insert", "(IC)Ljava/lang/StringBuffer;", java_lang_StringBuffer_insert__IC),
	M("setLength", "(I)V", java_lang_StringBuffer_setLength__I),
	M("reverse", "()Ljava/lang/StringBuffer;", java_lang_StringBuffer_reverse__),
	M("toString", "()Ljava/lang/String;", java_lang_StringBuffer_toString__),
};
static const uint16_t sb_refs[] = {offsetof(struct java_lang_StringBuffer, value)};

RtClass java_lang_StringBuffer__class = {
	.name = "java/lang/StringBuffer", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct java_lang_StringBuffer), .refs = sb_refs, .nrefs = 1,
	.methods = sb_methods, .nmethods = sizeof(sb_methods) / sizeof(sb_methods[0]), .init_state = RT_INIT_DONE,
};
