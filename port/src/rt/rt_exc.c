/*
 * rt_exc.c - raising exceptions from the runtime (null, bounds, division, casts, stores), the pending
 * exception protocol (rt_exc, rt_catch), reports of uncaught exceptions and fatal linkage errors.
 * Messages follow those of a current Java SE VM, so the tests can compare output with `java`.
 * Reliability: certain.
 */
#include "jl.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rt_fatal(const char *fmt, ...)
{
	va_list ap;
	fflush(stdout);
	fputs("j2me runtime: fatal: ", stderr);
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
	exit(70);
}

void rt_throw(jref exc)
{
	if (!exc)
		rt_throw_npe();
	else
		rt_exc = exc;
}

void rt_throw_new(RtClass *cls, const char *msg)
{
	if (rt_init_class(cls))
		return;
	rt_exc = rt_new(cls); /* rooted while the message is made */
	rt_throwable_fill(rt_exc);
	if (msg) {
		jref m = rt_string_from_utf8(msg);
		((struct java_lang_Throwable *)rt_exc)->message = m;
	}
}

void rt_throw_npe(void)
{
	rt_throw_new(&java_lang_NullPointerException__class, NULL);
}

void rt_throw_aioobe(jint index, jint length)
{
	char msg[80];
	snprintf(msg, sizeof(msg), "Index %d out of bounds for length %d", index, length);
	rt_throw_new(&java_lang_ArrayIndexOutOfBoundsException__class, msg);
}

void rt_throw_div0(void)
{
	rt_throw_new(&java_lang_ArithmeticException__class, "/ by zero");
}

void rt_throw_cce(jref obj, RtClass *to)
{
	char *a = rt_class_dotted_name(obj->cls), *b = rt_class_dotted_name(to);
	size_t n = strlen(a) + strlen(b) + 64;
	char *msg = malloc(n);
	if (msg)
		snprintf(msg, n, "class %s cannot be cast to class %s", a, b);
	rt_throw_new(&java_lang_ClassCastException__class, msg);
	free(msg);
	free(a);
	free(b);
}

void rt_throw_ase(jref value)
{
	char *a = rt_class_dotted_name(value->cls);
	rt_throw_new(&java_lang_ArrayStoreException__class, a);
	free(a);
}

jref rt_catch(void)
{
	jref e = rt_exc;
	rt_exc = NULL;
	return e;
}

void rt_report_uncaught(const char *context)
{
	jref e = rt_catch();
	if (!e)
		return;
	fflush(stdout);
	fprintf(stderr, "Exception in %s: ", context);
	RT_NATIVE_FRAME(F, r, 1, "rt_report_uncaught");
	r[0] = e;
	jl_throwable_print(e);
	rt_leave(&F);
}
