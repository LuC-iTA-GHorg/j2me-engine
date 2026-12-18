/*
 * rt_gc.c - object allocation and a precise mark & sweep collector with explicit roots.
 * Roots: the GC frames of the running methods (rt_top chain), the pending exception, the static reference
 * fields of the registered classes, and the global roots added by native code (rt_root_add, rt_root_range).
 * A collection runs inside rt_alloc when the bytes allocated since the last one exceed a threshold (twice
 * the live heap, at least 4 MiB), so every reference held across an allocation must be in a frame or a root.
 * Design and reasons: docs/ENGINE.md ("Memory"). Reliability: certain (own design).
 */
#include "rt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

RtFrame *rt_top;
jref rt_exc;

static struct RtObject *all_objects;
static size_t heap_bytes, bytes_since_gc, threshold = 4u << 20;
static uint32_t epoch = 1;

typedef struct {
	jref *base;
	int count;
} Root;

static Root *roots;
static int nroots, caproots;
static RtClass *const **class_lists;
static int *class_counts, nclass_lists;

static jref *mark_stack;
static size_t mark_top, mark_cap;

void rt_root_range(jref *base, int count)
{
	if (nroots == caproots) {
		caproots = caproots ? caproots * 2 : 64;
		roots = realloc(roots, (size_t)caproots * sizeof(Root));
		if (!roots)
			rt_fatal("out of memory (roots)");
	}
	roots[nroots].base = base;
	roots[nroots].count = count;
	nroots++;
}

void rt_root_add(jref *slot)
{
	rt_root_range(slot, 1);
}

void rt_root_remove(jref *slot)
{
	for (int i = 0; i < nroots; i++)
		if (roots[i].base == slot) {
			roots[i] = roots[--nroots];
			return;
		}
}

void rt_register_classes(RtClass *const *classes, int n)
{
	class_lists = realloc((void *)class_lists, (size_t)(nclass_lists + 1) * sizeof(*class_lists));
	class_counts = realloc(class_counts, (size_t)(nclass_lists + 1) * sizeof(int));
	if (!class_lists || !class_counts)
		rt_fatal("out of memory (classes)");
	class_lists[nclass_lists] = classes;
	class_counts[nclass_lists++] = n;
}

size_t rt_heap_bytes(void)
{
	return heap_bytes;
}

static void push(jref o)
{
	if (!o || o->gc_mark == epoch)
		return;
	o->gc_mark = epoch;
	if (mark_top == mark_cap) {
		mark_cap = mark_cap ? mark_cap * 2 : 4096;
		mark_stack = realloc(mark_stack, mark_cap * sizeof(jref));
		if (!mark_stack)
			rt_fatal("out of memory (mark stack)");
	}
	mark_stack[mark_top++] = o;
}

static void scan(jref o)
{
	RtClass *c = o->cls;
	if (c->flags & RT_CLS_ARRAY) {
		if (c->elem == 'L') {
			jref *el = RT_ADATA(o, jref);
			for (jint i = 0; i < RT_ALEN(o); i++)
				push(el[i]);
		}
		return;
	}
	for (; c; c = c->super)
		for (int i = 0; i < c->nrefs; i++)
			push(*(jref *)((char *)o + c->refs[i]));
}

static void mark_roots(void)
{
	for (RtFrame *f = rt_top; f; f = f->prev) {
		for (int i = 0; i < f->nl; i++)
			push(f->l[i]);
		for (int i = 0; i < f->ns; i++)
			push(f->s[i]);
	}
	push(rt_exc);
	for (int i = 0; i < nroots; i++)
		for (int k = 0; k < roots[i].count; k++)
			push(roots[i].base[k]);
	for (int l = 0; l < nclass_lists; l++)
		for (int i = 0; i < class_counts[l]; i++) {
			RtClass *c = class_lists[l][i];
			for (int k = 0; k < c->nstatics; k++)
				push(*c->statics[k]);
			push(c->class_object);
		}
}

static void (*finalizer_of(RtClass *c))(jref)
{
	for (; c; c = c->super)
		if (c->finalize)
			return c->finalize;
	return NULL;
}

static void sweep(void)
{
	struct RtObject **link = &all_objects;
	while (*link) {
		struct RtObject *o = *link;
		if (o->gc_mark == epoch) {
			link = &o->gc_next;
			continue;
		}
		*link = o->gc_next;
		void (*fin)(jref) = finalizer_of(o->cls);
		if (fin)
			fin(o);
		heap_bytes -= o->gc_size;
		free(o);
	}
}

void rt_gc(void)
{
	epoch++;
	if (epoch == 0)
		epoch = 1;
	mark_top = 0;
	mark_roots();
	while (mark_top > 0)
		scan(mark_stack[--mark_top]);
	sweep();
	bytes_since_gc = 0;
	threshold = heap_bytes * 2 > (4u << 20) ? heap_bytes * 2 : (4u << 20);
}

jref rt_alloc(RtClass *cls, size_t size)
{
	if (bytes_since_gc > threshold)
		rt_gc();
	struct RtObject *o = calloc(1, size);
	if (!o) {
		rt_gc();
		o = calloc(1, size);
		if (!o)
			rt_fatal("out of memory allocating %u bytes for %s", (unsigned)size, cls->name);
	}
	o->cls = cls;
	o->gc_size = (uint32_t)size;
	o->gc_next = all_objects;
	all_objects = o;
	heap_bytes += size;
	bytes_since_gc += size;
	return o;
}

jref rt_new(RtClass *cls)
{
	return rt_alloc(cls, cls->size);
}
