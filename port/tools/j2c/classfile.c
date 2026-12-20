/*
 * classfile.c - class file parser (constant pool, fields, methods, Code, ConstantValue).
 * Source: JVM specification (Java SE 8), sections 4.1-4.7. Reliability: certain.
 * Unknown attributes (StackMapTable, LineNumberTable, ...) are skipped: the translator does its own flow analysis.
 */
#include "classfile.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	const uint8_t *d;
	size_t size, pos;
	int bad;
} Reader;

static uint32_t u1(Reader *r)
{
	if (r->pos + 1 > r->size) {
		r->bad = 1;
		return 0;
	}
	return r->d[r->pos++];
}

static uint32_t u2(Reader *r)
{
	uint32_t v = u1(r) << 8;
	return v | u1(r);
}

static uint32_t u4(Reader *r)
{
	uint32_t v = u2(r) << 16;
	return v | u2(r);
}

static void skip(Reader *r, size_t n)
{
	if (r->pos + n > r->size)
		r->bad = 1;
	else
		r->pos += n;
}

static void parse_cp_entry(Reader *r, CpEntry *e)
{
	switch (e->tag) {
	case CP_UTF8:
		e->utf8_len = (uint16_t)u2(r);
		if (r->pos + e->utf8_len > r->size) {
			r->bad = 1;
			return;
		}
		e->utf8 = xcalloc((size_t)e->utf8_len + 1, 1);
		memcpy(e->utf8, r->d + r->pos, e->utf8_len);
		e->utf8[e->utf8_len] = 0;
		r->pos += e->utf8_len;
		break;
	case CP_INTEGER:
	case CP_FLOAT:
		e->bits = u4(r);
		break;
	case CP_LONG:
	case CP_DOUBLE:
		e->bits64 = (uint64_t)u4(r) << 32;
		e->bits64 |= u4(r);
		break;
	case CP_CLASS:
	case CP_STRING:
		e->a = (uint16_t)u2(r);
		break;
	case CP_FIELDREF:
	case CP_METHODREF:
	case CP_IMETHODREF:
	case CP_NAMETYPE:
		e->a = (uint16_t)u2(r);
		e->b = (uint16_t)u2(r);
		break;
	default:
		r->bad = 1;
	}
}

static void parse_cp(Reader *r, ClassFile *c)
{
	c->cp_count = (int)u2(r);
	c->cp = xcalloc((size_t)c->cp_count + 1, sizeof(CpEntry));
	for (int i = 1; i < c->cp_count && !r->bad; i++) {
		c->cp[i].tag = (uint8_t)u1(r);
		parse_cp_entry(r, &c->cp[i]);
		if (c->cp[i].tag == CP_LONG || c->cp[i].tag == CP_DOUBLE)
			i++;
	}
}

const char *cp_utf8(const ClassFile *c, int i)
{
	if (i <= 0 || i >= c->cp_count || c->cp[i].tag != CP_UTF8)
		return "?";
	return c->cp[i].utf8;
}

const char *cp_class_name(const ClassFile *c, int i)
{
	if (i <= 0 || i >= c->cp_count || c->cp[i].tag != CP_CLASS)
		return "?";
	return cp_utf8(c, c->cp[i].a);
}

void cp_member(const ClassFile *c, int i, const char **cls, const char **name, const char **desc)
{
	const CpEntry *e = &c->cp[i];
	const CpEntry *nt = &c->cp[e->b];
	*cls = cp_class_name(c, e->a);
	*name = cp_utf8(c, nt->a);
	*desc = cp_utf8(c, nt->b);
}

static void parse_code(Reader *r, Method *m)
{
	m->max_stack = (uint16_t)u2(r);
	m->max_locals = (uint16_t)u2(r);
	m->code_len = u4(r);
	m->code = r->d + r->pos;
	skip(r, m->code_len);
	m->nexc = (int)u2(r);
	m->exc = xcalloc((size_t)m->nexc + 1, sizeof(ExcEntry));
	for (int i = 0; i < m->nexc; i++) {
		m->exc[i].start = (uint16_t)u2(r);
		m->exc[i].end = (uint16_t)u2(r);
		m->exc[i].handler = (uint16_t)u2(r);
		m->exc[i].catch_type = (uint16_t)u2(r);
	}
	int nattr = (int)u2(r);
	for (int i = 0; i < nattr && !r->bad; i++) {
		u2(r);
		skip(r, u4(r));
	}
}

/* Attributes of a field or a method: keeps Code and ConstantValue. */
static void parse_member_attrs(Reader *r, const ClassFile *c, Method *m, Field *f)
{
	int nattr = (int)u2(r);
	for (int i = 0; i < nattr && !r->bad; i++) {
		const char *aname = cp_utf8(c, (int)u2(r));
		uint32_t len = u4(r);
		size_t end = r->pos + len;
		if (m && strcmp(aname, "Code") == 0)
			parse_code(r, m);
		else if (f && strcmp(aname, "ConstantValue") == 0)
			f->const_index = (uint16_t)u2(r);
		r->pos = end;
		if (end > r->size)
			r->bad = 1;
	}
}

static void parse_members(Reader *r, ClassFile *c)
{
	c->nfields = (int)u2(r);
	c->fields = xcalloc((size_t)c->nfields + 1, sizeof(Field));
	for (int i = 0; i < c->nfields && !r->bad; i++) {
		Field *f = &c->fields[i];
		f->flags = (uint16_t)u2(r);
		f->name = cp_utf8(c, (int)u2(r));
		f->desc = cp_utf8(c, (int)u2(r));
		parse_member_attrs(r, c, NULL, f);
	}
	c->nmethods = (int)u2(r);
	c->methods = xcalloc((size_t)c->nmethods + 1, sizeof(Method));
	for (int i = 0; i < c->nmethods && !r->bad; i++) {
		Method *m = &c->methods[i];
		m->flags = (uint16_t)u2(r);
		m->name = cp_utf8(c, (int)u2(r));
		m->desc = cp_utf8(c, (int)u2(r));
		parse_member_attrs(r, c, m, NULL);
	}
}

int class_parse(ClassFile *c, uint8_t *data, size_t size, const char *what)
{
	Reader r = {data, size, 0, 0};
	memset(c, 0, sizeof(*c));
	c->data = data;
	if (u4(&r) != 0xCAFEBABEu) {
		fprintf(stderr, "j2c: %s: not a class file\n", what);
		return -1;
	}
	skip(&r, 4); /* minor, major version */
	parse_cp(&r, c);
	c->flags = (uint16_t)u2(&r);
	c->name = cp_class_name(c, (int)u2(&r));
	int super = (int)u2(&r);
	c->super = super ? cp_class_name(c, super) : NULL;
	c->nifaces = (int)u2(&r);
	c->ifaces = xcalloc((size_t)c->nifaces + 1, sizeof(char *));
	for (int i = 0; i < c->nifaces; i++)
		c->ifaces[i] = cp_class_name(c, (int)u2(&r));
	parse_members(&r, c);
	if (r.bad) {
		fprintf(stderr, "j2c: %s: truncated or malformed class file\n", what);
		return -1;
	}
	return 0;
}
