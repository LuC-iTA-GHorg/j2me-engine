/*
 * jl_string2.c - java.lang.String: substrings, transformations, valueOf, and the class descriptor.
 * Source: CLDC 1.1 API. Reliability: certain.
 */
#include "jl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LEN(s) RT_STR_LEN(s)
#define CH(s) RT_STR_CHARS(s)

int jl_string_index_check(jref s, jint begin, jint end);
jint java_lang_String_indexOf__I(jref self, jint ch);

jref java_lang_String_substring__II(jref self, jint begin, jint end)
{
	if (jl_string_index_check(self, begin, end))
		return NULL;
	if (begin == 0 && end == LEN(self))
		return self;
	return rt_string_from_chars(CH(self) + begin, end - begin);
}

jref java_lang_String_substring__I(jref self, jint begin)
{
	return java_lang_String_substring__II(self, begin, LEN(self));
}

jref java_lang_String_trim__(jref self)
{
	jint b = 0, e = LEN(self);
	while (b < e && CH(self)[b] <= ' ')
		b++;
	while (e > b && CH(self)[e - 1] <= ' ')
		e--;
	return java_lang_String_substring__II(self, b, e);
}

jref java_lang_String_toCharArray__(jref self)
{
	jref a = rt_new_array(rt_array_of(&rt_prim_C), LEN(self));
	memcpy(RT_ADATA(a, jchar), CH(self), (size_t)LEN(self) * sizeof(jchar));
	return a;
}

jref java_lang_String_toString__(jref self)
{
	return self;
}

jref java_lang_String_intern__(jref self)
{
	return rt_intern(self);
}

jref java_lang_String_concat__Ljava_lang_String_2(jref self, jref o)
{
	if (rt_nchk(o))
		return NULL;
	if (LEN(o) == 0)
		return self;
	jref r = rt_string_new(LEN(self) + LEN(o));
	memcpy(CH(r), CH(self), (size_t)LEN(self) * sizeof(jchar));
	memcpy(CH(r) + LEN(self), CH(o), (size_t)LEN(o) * sizeof(jchar));
	return r;
}

jref java_lang_String_replace__CC(jref self, jint from, jint to)
{
	if (java_lang_String_indexOf__I(self, from) < 0)
		return self;
	jref r = rt_string_from_chars(CH(self), LEN(self));
	for (jint i = 0; i < LEN(r); i++)
		if (CH(r)[i] == from)
			CH(r)[i] = (jchar)to;
	return r;
}

static jref map_case(jref self, int upper)
{
	jref r = rt_string_from_chars(CH(self), LEN(self));
	for (jint i = 0; i < LEN(r); i++) {
		jchar c = CH(r)[i];
		if (upper && c >= 'a' && c <= 'z')
			CH(r)[i] = (jchar)(c - 32);
		else if (!upper && c >= 'A' && c <= 'Z')
			CH(r)[i] = (jchar)(c + 32);
	}
	return r;
}

jref java_lang_String_toUpperCase__(jref self) { return map_case(self, 1); }
jref java_lang_String_toLowerCase__(jref self) { return map_case(self, 0); }

jref java_lang_String_getBytes__(jref self)
{
	size_t size;
	char *u = rt_string_to_utf8_n(self, &size);
	jint n = (jint)size; /* not strlen: U+0000 is a 0 byte inside the string */
	jref a = rt_new_array(rt_array_of(&rt_prim_B), n);
	memcpy(RT_ADATA(a, int8_t), u, (size_t)n);
	free(u);
	return a;
}

jref java_lang_String_valueOf__I(jint v) { return rt_string_of_int(v, 10); }

jref java_lang_String_valueOf__C(jint c)
{
	jchar ch = (jchar)c;
	return rt_string_from_chars(&ch, 1);
}

jref java_lang_String_valueOf__Z(jint b) { return rt_string_from_utf8(b ? "true" : "false"); }

jref java_lang_String_valueOf__J(jlong v)
{
	char buf[32];
	snprintf(buf, sizeof(buf), "%lld", (long long)v);
	return rt_string_from_utf8(buf);
}

jref java_lang_String_valueOf__Ljava_lang_Object_2(jref o)
{
	if (!o)
		return rt_string_from_utf8("null");
	RtFn fn = rt_find_method(o->cls, "toString", "()Ljava/lang/String;");
	return ((jref(*)(jref))fn)(o);
}

jref java_lang_String_valueOf___3C(jref a)
{
	return rt_nchk(a) ? NULL : rt_string_from_chars(RT_ADATA(a, jchar), RT_ALEN(a));
}

/* Natives of jl_string.c used by the method table. */
jint java_lang_String_length__(jref);
jint java_lang_String_charAt__I(jref, jint);
jint java_lang_String_equals__Ljava_lang_Object_2(jref, jref);
jint java_lang_String_hashCode__(jref);
jint java_lang_String_indexOf__II(jref, jint, jint);
jint java_lang_String_lastIndexOf__I(jref, jint);
jint java_lang_String_lastIndexOf__II(jref, jint, jint);
jint java_lang_String_indexOf__Ljava_lang_String_2(jref, jref);
jint java_lang_String_indexOf__Ljava_lang_String_2I(jref, jref, jint);
jint java_lang_String_startsWith__Ljava_lang_String_2(jref, jref);
jint java_lang_String_startsWith__Ljava_lang_String_2I(jref, jref, jint);
jint java_lang_String_endsWith__Ljava_lang_String_2(jref, jref);
jint java_lang_String_compareTo__Ljava_lang_String_2(jref, jref);
jint java_lang_String_equalsIgnoreCase__Ljava_lang_String_2(jref, jref);

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod string_methods[] = {
	M("length", "()I", java_lang_String_length__),
	M("charAt", "(I)C", java_lang_String_charAt__I),
	M("equals", "(Ljava/lang/Object;)Z", java_lang_String_equals__Ljava_lang_Object_2),
	M("hashCode", "()I", java_lang_String_hashCode__),
	M("indexOf", "(I)I", java_lang_String_indexOf__I),
	M("indexOf", "(II)I", java_lang_String_indexOf__II),
	M("lastIndexOf", "(I)I", java_lang_String_lastIndexOf__I),
	M("lastIndexOf", "(II)I", java_lang_String_lastIndexOf__II),
	M("indexOf", "(Ljava/lang/String;)I", java_lang_String_indexOf__Ljava_lang_String_2),
	M("indexOf", "(Ljava/lang/String;I)I", java_lang_String_indexOf__Ljava_lang_String_2I),
	M("startsWith", "(Ljava/lang/String;)Z", java_lang_String_startsWith__Ljava_lang_String_2),
	M("startsWith", "(Ljava/lang/String;I)Z", java_lang_String_startsWith__Ljava_lang_String_2I),
	M("endsWith", "(Ljava/lang/String;)Z", java_lang_String_endsWith__Ljava_lang_String_2),
	M("compareTo", "(Ljava/lang/String;)I", java_lang_String_compareTo__Ljava_lang_String_2),
	M("equalsIgnoreCase", "(Ljava/lang/String;)Z", java_lang_String_equalsIgnoreCase__Ljava_lang_String_2),
	M("substring", "(I)Ljava/lang/String;", java_lang_String_substring__I),
	M("substring", "(II)Ljava/lang/String;", java_lang_String_substring__II),
	M("trim", "()Ljava/lang/String;", java_lang_String_trim__),
	M("toCharArray", "()[C", java_lang_String_toCharArray__),
	M("toString", "()Ljava/lang/String;", java_lang_String_toString__),
	M("intern", "()Ljava/lang/String;", java_lang_String_intern__),
	M("concat", "(Ljava/lang/String;)Ljava/lang/String;", java_lang_String_concat__Ljava_lang_String_2),
	M("replace", "(CC)Ljava/lang/String;", java_lang_String_replace__CC),
	M("toUpperCase", "()Ljava/lang/String;", java_lang_String_toUpperCase__),
	M("toLowerCase", "()Ljava/lang/String;", java_lang_String_toLowerCase__),
	M("getBytes", "()[B", java_lang_String_getBytes__),
};
static const uint16_t string_refs[] = {offsetof(struct java_lang_String, value)};

RtClass java_lang_String__class = {
	.name = "java/lang/String", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct java_lang_String), .refs = string_refs, .nrefs = 1,
	.methods = string_methods, .nmethods = sizeof(string_methods) / sizeof(string_methods[0]), .init_state = RT_INIT_DONE,
};
