/*
 * rt_class.c - class relations (instanceof, assignability), array classes and array allocation, static
 * initialization on first use, and virtual / interface dispatch by name and descriptor with a per-site cache.
 * Source: JVM specification (Java SE 8), 2.17.4 (initialization), 6.5 checkcast / instanceof (assignability),
 * 5.4.6 (method selection). Reliability: certain.
 */
#include "rt.h"
#include "jl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PRIM(L, CH, SIZE, NAME) RtClass rt_prim_##L = {.name = NAME, .flags = RT_CLS_PRIMITIVE, .elem_size = SIZE, .elem = CH}
PRIM(Z, 'Z', 1, "boolean");
PRIM(B, 'B', 1, "byte");
PRIM(C, 'C', 2, "char");
PRIM(S, 'S', 2, "short");
PRIM(I, 'I', 4, "int");
PRIM(J, 'J', 8, "long");
PRIM(F, 'F', 4, "float");
PRIM(D, 'D', 8, "double");

static int implements(const RtClass *c, const RtClass *iface)
{
	for (; c; c = c->super)
		for (int i = 0; i < c->ninterfaces; i++)
			if (c->interfaces[i] == iface || implements(c->interfaces[i], iface))
				return 1;
	return 0;
}

int rt_is_assignable(RtClass *from, RtClass *to)
{
	if (from == to)
		return 1;
	if ((from->flags | to->flags) & RT_CLS_PRIMITIVE)
		return 0;
	if (to == &java_lang_Object__class)
		return 1;
	if (to->flags & RT_ACC_INTERFACE)
		return implements(from, to);
	if (to->flags & RT_CLS_ARRAY) {
		if (!(from->flags & RT_CLS_ARRAY))
			return 0;
		return rt_is_assignable(from->component, to->component);
	}
	for (RtClass *c = from->super; c; c = c->super)
		if (c == to)
			return 1;
	return 0;
}

int rt_instanceof(jref obj, RtClass *cls)
{
	return obj->cls == cls || rt_is_assignable(obj->cls, cls);
}

RtClass *rt_array_of(RtClass *elem)
{
	if (elem->array_class)
		return elem->array_class;
	RtClass *a = calloc(1, sizeof(RtClass));
	size_t n = strlen(elem->name);
	char *name = malloc(n + 4);
	if (!a || !name)
		rt_fatal("out of memory (array class)");
	if (elem->flags & RT_CLS_PRIMITIVE)
		name[0] = '[', name[1] = elem->elem, name[2] = 0;
	else if (elem->flags & RT_CLS_ARRAY)
		name[0] = '[', memcpy(name + 1, elem->name, n + 1);
	else
		name[0] = '[', name[1] = 'L', memcpy(name + 2, elem->name, n), name[n + 2] = ';', name[n + 3] = 0;
	a->name = name;
	a->super = &java_lang_Object__class;
	a->flags = RT_CLS_ARRAY | RT_ACC_FINAL | RT_ACC_PUBLIC;
	a->size = sizeof(RtArray);
	a->component = elem;
	a->init_state = RT_INIT_DONE;
	if (elem->flags & RT_CLS_PRIMITIVE) {
		a->elem = elem->elem;
		a->elem_size = elem->elem_size;
	} else {
		a->elem = 'L';
		a->elem_size = sizeof(jref);
	}
	elem->array_class = a;
	return a;
}

jref rt_new_array(RtClass *array_class, jint n)
{
	if (n < 0) {
		char msg[16];
		snprintf(msg, sizeof(msg), "%d", n);
		rt_throw_new(&java_lang_NegativeArraySizeException__class, msg);
		return NULL;
	}
	jref a = rt_alloc(array_class, sizeof(RtArray) + (size_t)n * array_class->elem_size);
	RT_ALEN(a) = n;
	return a;
}

static jref new_multi(RtClass *cls, const jint *dims, int ndims)
{
	RT_NATIVE_FRAME(F, r, 1, "rt_new_multi");
	r[0] = rt_new_array(cls, dims[0]);
	if (r[0] && ndims > 1)
		for (jint i = 0; i < dims[0]; i++) {
			jref sub = new_multi(cls->component, dims + 1, ndims - 1);
			RT_ADATA(r[0], jref)[i] = sub;
		}
	rt_leave(&F);
	return r[0];
}

jref rt_new_multi(RtClass *array_class, const jint *dims, int ndims)
{
	for (int i = 0; i < ndims; i++)
		if (dims[i] < 0)
			return rt_new_array(array_class, dims[i]);
	return new_multi(array_class, dims, ndims);
}

int rt_init_class_slow(RtClass *cls)
{
	if (cls->init_state == RT_INIT_DONE || cls->init_state == RT_INIT_RUNNING)
		return 0;
	if (cls->init_state == RT_INIT_FAILED) {
		rt_throw_new(&java_lang_NoClassDefFoundError__class, cls->name);
		return 1;
	}
	cls->init_state = RT_INIT_RUNNING;
	if (cls->super && rt_init_class(cls->super)) {
		cls->init_state = RT_INIT_FAILED;
		return 1;
	}
	if (cls->init)
		cls->init();
	if (rt_exc) {
		cls->init_state = RT_INIT_FAILED;
		return 1;
	}
	cls->init_state = RT_INIT_DONE;
	return 0;
}

RtFn rt_find_method(RtClass *cls, const char *name, const char *desc)
{
	for (RtClass *c = cls; c; c = c->super)
		for (int i = 0; i < c->nmethods; i++)
			if (strcmp(c->methods[i].name, name) == 0 && strcmp(c->methods[i].desc, desc) == 0)
				return c->methods[i].fn;
	return NULL;
}

RtFn rt_lookup_site(jref obj, RtSite *site)
{
	if (!obj) {
		rt_throw_npe();
		return NULL;
	}
	RtFn fn = rt_find_method(obj->cls, site->name, site->desc);
	if (!fn)
		rt_fatal("AbstractMethodError: %s.%s%s has no implementation in the runtime", obj->cls->name, site->name, site->desc);
	site->cls = obj->cls;
	site->fn = fn;
	return fn;
}

RtFn rt_special_fn(RtClass *cls, RtSite *site)
{
	if (site->fn)
		return site->fn;
	RtFn fn = rt_find_method(cls, site->name, site->desc);
	if (!fn)
		rt_fatal("AbstractMethodError: %s.%s%s has no implementation in the runtime", cls->name, site->name, site->desc);
	site->cls = cls;
	site->fn = fn;
	return fn;
}
