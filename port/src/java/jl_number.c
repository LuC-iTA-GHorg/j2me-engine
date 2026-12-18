/*
 * jl_number.c - java.lang.Integer and java.lang.Math (the CLDC 1.1 subset).
 * Source: CLDC 1.1 API (Integer.parseInt rules, Math.abs of MIN_VALUE). Reliability: certain.
 */
#include "jl.h"
#include "rt_ops.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------------------------------------------------------------- Integer */

void java_lang_Integer__init__I(jref self, jint v)
{
	((struct java_lang_Integer *)self)->value = v;
}

jint java_lang_Integer_intValue__(jref self)
{
	return ((struct java_lang_Integer *)self)->value;
}

jint java_lang_Integer_hashCode__(jref self)
{
	return ((struct java_lang_Integer *)self)->value;
}

jint java_lang_Integer_equals__Ljava_lang_Object_2(jref self, jref o)
{
	return o && o->cls == &java_lang_Integer__class && ((struct java_lang_Integer *)o)->value == ((struct java_lang_Integer *)self)->value;
}

jref java_lang_Integer_toString__(jref self)
{
	return rt_string_of_int(((struct java_lang_Integer *)self)->value, 10);
}

jref java_lang_Integer_toString__I(jint v)
{
	return rt_string_of_int(v, 10);
}

jref java_lang_Integer_toString__II(jint v, jint radix)
{
	return rt_string_of_int(v, radix);
}

jref java_lang_Integer_valueOf__I(jint v)
{
	jref o = rt_new(&java_lang_Integer__class);
	((struct java_lang_Integer *)o)->value = v;
	return o;
}

jint java_lang_Integer_parseInt__Ljava_lang_String_2I(jref s, jint radix)
{
	if (!s || radix < 2 || radix > 36 || RT_STR_LEN(s) == 0)
		goto bad;
	const jchar *c = RT_STR_CHARS(s);
	jint n = RT_STR_LEN(s), i = 0;
	int neg = c[0] == '-';
	if (c[0] == '-' || c[0] == '+')
		i++;
	if (i == n)
		goto bad;
	int64_t v = 0, limit = neg ? 2147483648LL : 2147483647LL;
	for (; i < n; i++) {
		int d = c[i] >= '0' && c[i] <= '9' ? c[i] - '0' : c[i] >= 'a' && c[i] <= 'z' ? c[i] - 'a' + 10 : c[i] >= 'A' && c[i] <= 'Z' ? c[i] - 'A' + 10 : 99;
		if (d >= radix)
			goto bad;
		v = v * radix + d;
		if (v > limit)
			goto bad;
	}
	return (jint)(neg ? -v : v);
bad:;
	char *u = rt_string_to_utf8(s), msg[200];
	snprintf(msg, sizeof(msg), s ? "For input string: \"%.150s\"" : "Cannot parse null string: %s", u);
	free(u);
	rt_throw_new(&java_lang_NumberFormatException__class, msg);
	return 0;
}

jint java_lang_Integer_parseInt__Ljava_lang_String_2(jref s)
{
	return java_lang_Integer_parseInt__Ljava_lang_String_2I(s, 10);
}

static const RtMethod integer_methods[] = {
	{"intValue", "()I", (RtFn)java_lang_Integer_intValue__},
	{"hashCode", "()I", (RtFn)java_lang_Integer_hashCode__},
	{"equals", "(Ljava/lang/Object;)Z", (RtFn)java_lang_Integer_equals__Ljava_lang_Object_2},
	{"toString", "()Ljava/lang/String;", (RtFn)java_lang_Integer_toString__},
};

RtClass java_lang_Integer__class = {
	.name = "java/lang/Integer", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct java_lang_Integer), .methods = integer_methods, .nmethods = sizeof(integer_methods) / sizeof(integer_methods[0]),
	.init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Math */

jint java_lang_Math_abs__I(jint a) { return a < 0 ? rt_ineg(a) : a; }
jlong java_lang_Math_abs__J(jlong a) { return a < 0 ? rt_lneg(a) : a; }
jfloat java_lang_Math_abs__F(jfloat a) { return fabsf(a); }
jdouble java_lang_Math_abs__D(jdouble a) { return fabs(a); }
jint java_lang_Math_max__II(jint a, jint b) { return a > b ? a : b; }
jint java_lang_Math_min__II(jint a, jint b) { return a < b ? a : b; }
jlong java_lang_Math_max__JJ(jlong a, jlong b) { return a > b ? a : b; }
jlong java_lang_Math_min__JJ(jlong a, jlong b) { return a < b ? a : b; }
jdouble java_lang_Math_sqrt__D(jdouble a) { return sqrt(a); }
jdouble java_lang_Math_sin__D(jdouble a) { return sin(a); }
jdouble java_lang_Math_cos__D(jdouble a) { return cos(a); }
jdouble java_lang_Math_tan__D(jdouble a) { return tan(a); }
jdouble java_lang_Math_floor__D(jdouble a) { return floor(a); }
jdouble java_lang_Math_ceil__D(jdouble a) { return ceil(a); }
jdouble java_lang_Math_toRadians__D(jdouble a) { return a / 180.0 * 3.14159265358979323846; }
jdouble java_lang_Math_toDegrees__D(jdouble a) { return a * 180.0 / 3.14159265358979323846; }

RtClass java_lang_Math__class = {
	.name = "java/lang/Math", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE,
};
