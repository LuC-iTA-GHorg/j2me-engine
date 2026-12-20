/*
 * jl_throwable.c - java.lang.Throwable and the exception and error classes of CLDC 1.1 that the runtime
 * raises or games catch. The stack trace is the list of GC frames ("Class.method(desc)") at construction.
 * Source: CLDC 1.1 API (class hierarchy, getMessage, toString, printStackTrace). Reliability: certain.
 */
#include "jl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TH(o) ((struct java_lang_Throwable *)(o))

void rt_throwable_fill(jref t)
{
	size_t len = 1;
	for (RtFrame *f = rt_top; f; f = f->prev)
		len += strlen(f->where) + 6;
	char *s = malloc(len), *p = s;
	if (!s)
		return;
	*p = 0;
	for (RtFrame *f = rt_top; f; f = f->prev)
		p += sprintf(p, "\tat %s\n", f->where);
	free(TH(t)->trace);
	TH(t)->trace = s;
}

static void throwable_finalize(jref t)
{
	free(TH(t)->trace);
}

void java_lang_Throwable__init__(jref self)
{
	rt_throwable_fill(self);
}

void java_lang_Throwable__init__Ljava_lang_String_2(jref self, jref msg)
{
	TH(self)->message = msg;
	rt_throwable_fill(self);
}

jref java_lang_Throwable_getMessage__(jref self)
{
	return TH(self)->message;
}

jref java_lang_Throwable_toString__(jref self)
{
	char *n = rt_class_dotted_name(self->cls), *m = TH(self)->message ? rt_string_to_utf8(TH(self)->message) : NULL;
	size_t len = strlen(n) + (m ? strlen(m) : 0) + 4;
	char *buf = malloc(len);
	if (!buf)
		rt_fatal("out of memory (Throwable.toString)");
	snprintf(buf, len, m ? "%s: %s" : "%s", n, m);
	jref s = rt_string_from_utf8(buf);
	free(buf);
	free(n);
	free(m);
	return s;
}

void jl_throwable_print(jref t)
{
	RT_NATIVE_FRAME(F, r, 1, "Throwable.printStackTrace()V");
	RtFn fn = rt_find_method(t->cls, "toString", "()Ljava/lang/String;");
	r[0] = ((jref(*)(jref))fn)(t);
	char *s = rt_string_to_utf8(r[0]);
	fflush(stdout);
	fprintf(stderr, "%s\n%s", s, TH(t)->trace ? TH(t)->trace : "");
	fflush(stderr);
	free(s);
	rt_leave(&F);
}

void java_lang_Throwable_printStackTrace__(jref self)
{
	jl_throwable_print(self);
}

static const RtMethod throwable_methods[] = {
	{"getMessage", "()Ljava/lang/String;", (RtFn)java_lang_Throwable_getMessage__},
	{"toString", "()Ljava/lang/String;", (RtFn)java_lang_Throwable_toString__},
	{"printStackTrace", "()V", (RtFn)java_lang_Throwable_printStackTrace__},
};
static const uint16_t throwable_refs[] = {offsetof(struct java_lang_Throwable, message)};

RtClass java_lang_Throwable__class = {
	.name = "java/lang/Throwable", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_lang_Throwable), .refs = throwable_refs, .nrefs = 1,
	.methods = throwable_methods, .nmethods = sizeof(throwable_methods) / sizeof(throwable_methods[0]),
	.init_state = RT_INIT_DONE, .finalize = throwable_finalize,
};

#define EXCEPTION RT_EXCEPTION_CLASS

EXCEPTION(java_lang_Exception, "java/lang/Exception", java_lang_Throwable)
EXCEPTION(java_lang_Error, "java/lang/Error", java_lang_Throwable)
EXCEPTION(java_lang_RuntimeException, "java/lang/RuntimeException", java_lang_Exception)
EXCEPTION(java_lang_NullPointerException, "java/lang/NullPointerException", java_lang_RuntimeException)
EXCEPTION(java_lang_ArithmeticException, "java/lang/ArithmeticException", java_lang_RuntimeException)
EXCEPTION(java_lang_ClassCastException, "java/lang/ClassCastException", java_lang_RuntimeException)
EXCEPTION(java_lang_IndexOutOfBoundsException, "java/lang/IndexOutOfBoundsException", java_lang_RuntimeException)
EXCEPTION(java_lang_ArrayIndexOutOfBoundsException, "java/lang/ArrayIndexOutOfBoundsException", java_lang_IndexOutOfBoundsException)
EXCEPTION(java_lang_StringIndexOutOfBoundsException, "java/lang/StringIndexOutOfBoundsException", java_lang_IndexOutOfBoundsException)
EXCEPTION(java_lang_NegativeArraySizeException, "java/lang/NegativeArraySizeException", java_lang_RuntimeException)
EXCEPTION(java_lang_ArrayStoreException, "java/lang/ArrayStoreException", java_lang_RuntimeException)
EXCEPTION(java_lang_IllegalArgumentException, "java/lang/IllegalArgumentException", java_lang_RuntimeException)
EXCEPTION(java_lang_NumberFormatException, "java/lang/NumberFormatException", java_lang_IllegalArgumentException)
EXCEPTION(java_lang_IllegalStateException, "java/lang/IllegalStateException", java_lang_RuntimeException)
EXCEPTION(java_lang_SecurityException, "java/lang/SecurityException", java_lang_RuntimeException)
EXCEPTION(java_lang_InterruptedException, "java/lang/InterruptedException", java_lang_Exception)
EXCEPTION(java_lang_NoClassDefFoundError, "java/lang/NoClassDefFoundError", java_lang_Error)
EXCEPTION(java_lang_OutOfMemoryError, "java/lang/OutOfMemoryError", java_lang_Error)
EXCEPTION(java_io_IOException, "java/io/IOException", java_lang_Exception)
EXCEPTION(java_io_EOFException, "java/io/EOFException", java_io_IOException)
