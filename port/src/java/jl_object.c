/*
 * jl_object.c - java.lang.Object, Class, Integer, Math and the Runnable interface.
 * Source: CLDC 1.1 API. Reliability: certain (identity hash codes are arbitrary in Java, here derived from
 * the address, stable because objects never move).
 */
#include "jl.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

jint rt_identity_hash(jref obj)
{
	uintptr_t a = (uintptr_t)obj;
	return (jint)(uint32_t)((a >> 4) ^ (a >> 36));
}

/* ---------------------------------------------------------------- Object */

void java_lang_Object__init__(jref self)
{
	(void)self;
}

jint java_lang_Object_hashCode__(jref self)
{
	return rt_identity_hash(self);
}

jint java_lang_Object_equals__Ljava_lang_Object_2(jref self, jref other)
{
	return self == other;
}

jref java_lang_Object_getClass__(jref self)
{
	return rt_class_object(self->cls);
}

jref java_lang_Object_toString__(jref self)
{
	char *n = rt_class_dotted_name(self->cls), buf[300];
	snprintf(buf, sizeof(buf), "%s@%x", n, (unsigned)rt_hash_code(self));
	free(n);
	return rt_exc ? NULL : rt_string_from_utf8(buf);
}

void java_lang_Object_notify__(jref self) { (void)self; }
void java_lang_Object_notifyAll__(jref self) { (void)self; }
void java_lang_Object_wait__(jref self) { (void)self; }

static const RtMethod object_methods[] = {
	{"hashCode", "()I", (RtFn)java_lang_Object_hashCode__},
	{"equals", "(Ljava/lang/Object;)Z", (RtFn)java_lang_Object_equals__Ljava_lang_Object_2},
	{"getClass", "()Ljava/lang/Class;", (RtFn)java_lang_Object_getClass__},
	{"toString", "()Ljava/lang/String;", (RtFn)java_lang_Object_toString__},
	{"notify", "()V", (RtFn)java_lang_Object_notify__},
	{"notifyAll", "()V", (RtFn)java_lang_Object_notifyAll__},
	{"wait", "()V", (RtFn)java_lang_Object_wait__},
};

RtClass java_lang_Object__class = {
	.name = "java/lang/Object", .flags = RT_ACC_PUBLIC, .size = sizeof(struct java_lang_Object),
	.methods = object_methods, .nmethods = sizeof(object_methods) / sizeof(object_methods[0]), .init_state = RT_INIT_DONE,
};

RtClass java_lang_Runnable__class = {.name = "java/lang/Runnable", .flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT,
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};

jint rt_hash_code(jref obj)
{
	RtFn fn = rt_find_method(obj->cls, "hashCode", "()I");
	return ((jint(*)(jref))fn)(obj);
}

int rt_equals(jref a, jref b)
{
	RtFn fn = rt_find_method(a->cls, "equals", "(Ljava/lang/Object;)Z");
	return ((jint(*)(jref, jref))fn)(a, b) != 0;
}

/* ---------------------------------------------------------------- Class */

char *rt_class_dotted_name(const RtClass *cls)
{
	size_t n = strlen(cls->name);
	char *s = malloc(n + 1);
	if (!s)
		rt_fatal("out of memory (class name)");
	for (size_t i = 0; i <= n; i++)
		s[i] = cls->name[i] == '/' ? '.' : cls->name[i];
	return s;
}

jref rt_class_object(RtClass *cls)
{
	if (!cls->class_object) {
		jref c = rt_new(&java_lang_Class__class);
		((struct java_lang_Class *)c)->of = cls;
		cls->class_object = c;
		rt_root_add(&cls->class_object);
	}
	return cls->class_object;
}

jref java_lang_Class_getName__(jref self)
{
	struct java_lang_Class *c = (struct java_lang_Class *)self;
	if (!c->name) {
		char *n = rt_class_dotted_name(c->of);
		jref s = rt_string_from_utf8(n);
		free(n);
		c->name = s;
	}
	return c->name;
}

jint java_lang_Class_isInstance__Ljava_lang_Object_2(jref self, jref obj)
{
	return obj && rt_instanceof(obj, ((struct java_lang_Class *)self)->of);
}

jref java_lang_Class_toString__(jref self)
{
	struct java_lang_Class *c = (struct java_lang_Class *)self;
	char *n = rt_class_dotted_name(c->of);
	size_t len = strlen(n) + 12;
	char *buf = malloc(len);
	if (!buf)
		rt_fatal("out of memory (Class.toString)");
	snprintf(buf, len, "%s%s", (c->of->flags & RT_ACC_INTERFACE) ? "interface " : "class ", n);
	jref s = rt_string_from_utf8(buf);
	free(buf);
	free(n);
	return s;
}

/* getResourceAsStream is implemented with the other streams (jio_resource.c). */
jref java_lang_Class_getResourceAsStream__Ljava_lang_String_2(jref self, jref name);

static const RtMethod class_methods[] = {
	{"getName", "()Ljava/lang/String;", (RtFn)java_lang_Class_getName__},
	{"isInstance", "(Ljava/lang/Object;)Z", (RtFn)java_lang_Class_isInstance__Ljava_lang_Object_2},
	{"toString", "()Ljava/lang/String;", (RtFn)java_lang_Class_toString__},
	{"getResourceAsStream", "(Ljava/lang/String;)Ljava/io/InputStream;", (RtFn)java_lang_Class_getResourceAsStream__Ljava_lang_String_2},
};
static const uint16_t class_refs[] = {offsetof(struct java_lang_Class, name)};

RtClass java_lang_Class__class = {
	.name = "java/lang/Class", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct java_lang_Class), .refs = class_refs, .nrefs = 1,
	.methods = class_methods, .nmethods = sizeof(class_methods) / sizeof(class_methods[0]), .init_state = RT_INIT_DONE,
};
