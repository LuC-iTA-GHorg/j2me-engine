/*
 * program.c - class lookup, field and method resolution, external references, string literals.
 * Source: JVM specification (Java SE 8), 5.4.3.2 (field resolution) and 5.4.3.3 (method resolution).
 * Reliability: certain.
 */
#include "program.h"

#include <stdlib.h>
#include <string.h>

ClassFile *prog_find(const Program *p, const char *name)
{
	for (int i = 0; i < p->nclasses; i++)
		if (strcmp(p->classes[i]->name, name) == 0)
			return p->classes[i];
	return NULL;
}

int prog_is_game(const Program *p, const char *name)
{
	return prog_find(p, name) != NULL;
}

void prog_add_ext(Program *p, int kind, const char *cls, const char *name, const char *desc)
{
	for (int i = 0; i < p->next; i++) {
		const ExtRef *e = &p->ext[i];
		if (e->kind == kind && strcmp(e->cls, cls) == 0 && strcmp(e->name, name) == 0 && strcmp(e->desc, desc) == 0)
			return;
	}
	if (p->next == p->capext) {
		p->capext = p->capext ? p->capext * 2 : 64;
		p->ext = xrealloc(p->ext, (size_t)p->capext * sizeof(ExtRef));
	}
	ExtRef *e = &p->ext[p->next++];
	e->kind = kind;
	e->cls = cls;
	e->name = name;
	e->desc = desc;
}

int prog_lit(Program *p, const char *utf8)
{
	for (int i = 0; i < p->nlits; i++)
		if (strcmp(p->lits[i], utf8) == 0)
			return i;
	if (p->nlits == p->caplits) {
		p->caplits = p->caplits ? p->caplits * 2 : 64;
		p->lits = xrealloc(p->lits, (size_t)p->caplits * sizeof(char *));
	}
	p->lits[p->nlits] = utf8;
	return p->nlits++;
}

static const Field *own_field(const ClassFile *c, const char *name, const char *desc)
{
	for (int i = 0; i < c->nfields; i++)
		if (strcmp(c->fields[i].name, name) == 0 && strcmp(c->fields[i].desc, desc) == 0)
			return &c->fields[i];
	return NULL;
}

ClassFile *prog_field_owner(const Program *p, const char *cls, const char *name, const char *desc, const Field **field)
{
	ClassFile *c = prog_find(p, cls);
	if (!c)
		return NULL;
	const Field *f = own_field(c, name, desc);
	if (f) {
		*field = f;
		return c;
	}
	for (int i = 0; i < c->nifaces; i++) {
		ClassFile *o = prog_field_owner(p, c->ifaces[i], name, desc, field);
		if (o)
			return o;
	}
	return c->super ? prog_field_owner(p, c->super, name, desc, field) : NULL;
}

static const Method *own_method(const ClassFile *c, const char *name, const char *desc)
{
	for (int i = 0; i < c->nmethods; i++)
		if (strcmp(c->methods[i].name, name) == 0 && strcmp(c->methods[i].desc, desc) == 0)
			return &c->methods[i];
	return NULL;
}

ClassFile *prog_method_owner(const Program *p, const char *cls, const char *name, const char *desc, const char **ext_cls)
{
	const char *cur = cls;
	for (;;) {
		ClassFile *c = prog_find(p, cur);
		if (!c) {
			*ext_cls = cur;
			return NULL;
		}
		const Method *m = own_method(c, name, desc);
		if (m && m->code)
			return c;
		if (!c->super) {
			*ext_cls = cls;
			return NULL;
		}
		cur = c->super;
	}
}

const char *prog_system_base(const Program *p, const char *cls)
{
	const ClassFile *c;
	while ((c = prog_find(p, cls)) != NULL && c->super)
		cls = c->super;
	return cls;
}

static int cmp_ext(const void *a, const void *b)
{
	const ExtRef *x = a, *y = b;
	int r = strcmp(x->cls, y->cls);
	if (!r)
		r = x->kind - y->kind;
	if (!r)
		r = strcmp(x->name, y->name);
	return r ? r : strcmp(x->desc, y->desc);
}

void prog_sort_ext(Program *p)
{
	qsort(p->ext, (size_t)p->next, sizeof(ExtRef), cmp_ext);
}

int prog_declares(const Program *p, const char *cls, const char *name, const char *desc)
{
	const ClassFile *c = prog_find(p, cls);
	if (!c)
		return 0;
	if (own_method(c, name, desc))
		return 1;
	for (int i = 0; i < c->nifaces; i++)
		if (prog_declares(p, c->ifaces[i], name, desc))
			return 1;
	return c->super ? prog_declares(p, c->super, name, desc) : 0;
}
