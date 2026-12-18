/*
 * emit_class.c - C names of translated members, prototypes, and the C file of one class: call sites,
 * method functions, static fields, the RtClass descriptor (reference field offsets, virtual method table,
 * static roots, interfaces) and the static initializer driver. Layout rules: docs/ENGINE.md. Reliability: certain.
 */
#include "emit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *method_proto(const char *cname, const char *desc, int is_static, int with_names)
{
	char kinds[256], ret;
	int n = desc_args(desc, kinds, 256, &ret), w = 0;
	Buf b = {0};
	buf_printf(&b, "%s %s(", ctype(ret), cname);
	if (!is_static) {
		buf_put(&b, with_names ? "jref p0" : "jref");
		w = 1;
	}
	for (int i = 0; i < n; i++) {
		buf_printf(&b, "%s%s", (w || i) ? ", " : "", ctype(kinds[i]));
		if (with_names)
			buf_printf(&b, " %c%d", kinds[i] == 'A' ? 'p' : "ijfd"[kind_index(kinds[i])], w);
		w += (kinds[i] == 'J' || kinds[i] == 'D') ? 2 : 1;
	}
	buf_put(&b, (n || !is_static) ? ")" : "void)");
	return b.s;
}

static int same_args(const char *a, const char *b)
{
	const char *ea = strchr(a, ')'), *eb = strchr(b, ')');
	return ea - a == eb - b && strncmp(a, b, (size_t)(ea - a)) == 0;
}

char *game_method_cname(const ClassFile *c, const char *name, const char *desc)
{
	char *base = mangle_method(c->name, name, desc);
	for (int i = 0; i < c->nmethods; i++) {
		const Method *m = &c->methods[i];
		if (strcmp(m->name, name) == 0 && strcmp(m->desc, desc) != 0 && same_args(m->desc, desc)) {
			char *ret = mangle(strchr(desc, ')') + 1), *r = fmt("%s__%s", base, ret);
			free(ret);
			free(base);
			return r;
		}
	}
	return base;
}

char *game_field_cname(const ClassFile *c, const char *name, const char *desc)
{
	char *mn = mangle(name), *r = NULL;
	for (int i = 0; i < c->nfields && !r; i++)
		if (strcmp(c->fields[i].name, name) == 0 && strcmp(c->fields[i].desc, desc) != 0) {
			char *md = mangle(desc);
			r = fmt("f_%s__%s", mn, md);
			free(md);
		}
	if (!r)
		r = fmt("f_%s", mn);
	free(mn);
	return r;
}

static void emit_statics(const ClassFile *c, const char *mc, Buf *out)
{
	for (int i = 0; i < c->nfields; i++) {
		const Field *f = &c->fields[i];
		if (!(f->flags & ACC_STATIC))
			continue;
		char *fn = game_field_cname(c, f->name, f->desc);
		buf_printf(out, "%s %s__s_%s;\n", ctype(desc_kind(f->desc)), mc, fn + 2);
		free(fn);
	}
}

/* Offsets of the reference fields and addresses of the static reference fields. */
static void emit_roots(const ClassFile *c, const char *mc, Buf *out, int *nrefs, int *nstatics)
{
	*nrefs = *nstatics = 0;
	Buf refs = {0}, stat = {0};
	for (int i = 0; i < c->nfields; i++) {
		const Field *f = &c->fields[i];
		if (desc_kind(f->desc) != 'A')
			continue;
		char *fn = game_field_cname(c, f->name, f->desc);
		if (f->flags & ACC_STATIC)
			buf_printf(&stat, "\t&%s__s_%s,\n", mc, fn + 2), (*nstatics)++;
		else if (!(c->flags & ACC_INTERFACE))
			buf_printf(&refs, "\t(uint16_t)offsetof(struct %s, %s),\n", mc, fn), (*nrefs)++;
		free(fn);
	}
	if (*nrefs)
		buf_printf(out, "static const uint16_t %s__refs[] = {\n%s};\n", mc, refs.s);
	if (*nstatics)
		buf_printf(out, "static jref *const %s__statics[] = {\n%s};\n", mc, stat.s);
	buf_free(&refs);
	buf_free(&stat);
}

static int emit_vtable(const ClassFile *c, const char *mc, Buf *out)
{
	int n = 0;
	Buf b = {0};
	for (int i = 0; i < c->nmethods; i++) {
		const Method *m = &c->methods[i];
		if ((m->flags & (ACC_STATIC | ACC_PRIVATE)) || !m->code || m->name[0] == '<')
			continue;
		char *fn = game_method_cname(c, m->name, m->desc);
		buf_printf(&b, "\t{\"%s\", \"%s\", (RtFn)%s},\n", m->name, m->desc, fn);
		free(fn);
		n++;
	}
	if (n)
		buf_printf(out, "static const RtMethod %s__methods[] = {\n%s};\n", mc, b.s);
	buf_free(&b);
	return n;
}

/* Static initializer driver: ConstantValue attributes, then <clinit>. */
static void emit_initclass(Program *p, const ClassFile *c, const char *mc, Buf *out)
{
	buf_printf(out, "static void %s__initclass(void)\n{\n", mc);
	for (int i = 0; i < c->nfields; i++) {
		const Field *f = &c->fields[i];
		if (!(f->flags & ACC_STATIC) || !f->const_index)
			continue;
		char kind, *v = const_expr(p, c, f->const_index, &kind);
		char *fn = game_field_cname(c, f->name, f->desc);
		if (v)
			buf_printf(out, "\t%s__s_%s = %s;\n", mc, fn + 2, v);
		free(v);
		free(fn);
	}
	for (int i = 0; i < c->nmethods; i++)
		if (strcmp(c->methods[i].name, "<clinit>") == 0 && c->methods[i].code)
			buf_printf(out, "\t%s__clinit__();\n", mc);
	buf_put(out, "}\n");
}

static void emit_descriptor(Program *p, const ClassFile *c, const char *mc, Buf *out)
{
	int nrefs, nstatics, nmethods = emit_vtable(c, mc, out);
	emit_roots(c, mc, out, &nrefs, &nstatics);
	if (c->nifaces) {
		buf_printf(out, "static RtClass *const %s__ifaces[] = {", mc);
		for (int i = 0; i < c->nifaces; i++) {
			char *mi = mangle(c->ifaces[i]);
			buf_printf(out, "%s&%s__class", i ? ", " : "", mi);
			if (!prog_is_game(p, c->ifaces[i]))
				prog_add_ext(p, EXT_CLASS, c->ifaces[i], "", "");
			free(mi);
		}
		buf_put(out, "};\n");
	}
	emit_initclass(p, c, mc, out);
	int iface = (c->flags & ACC_INTERFACE) != 0;
	char *ms = c->super && !iface ? mangle(c->super) : NULL;
	if (ms && !prog_is_game(p, c->super))
		prog_add_ext(p, EXT_CLASS, c->super, "", "");
	buf_printf(out, "RtClass %s__class = {\n\t.name = \"%s\",\n\t.super = %s%s%s,\n", mc, c->name, ms ? "&" : "", ms ? ms : "NULL",
		ms ? "__class" : "");
	if (c->nifaces)
		buf_printf(out, "\t.interfaces = %s__ifaces,\n\t.ninterfaces = %d,\n", mc, c->nifaces);
	buf_printf(out, "\t.flags = 0x%04x,\n\t.size = sizeof(struct %s),\n", c->flags, iface ? "java_lang_Object" : mc);
	if (nrefs)
		buf_printf(out, "\t.refs = %s__refs,\n\t.nrefs = %d,\n", mc, nrefs);
	if (nmethods)
		buf_printf(out, "\t.methods = %s__methods,\n\t.nmethods = %d,\n", mc, nmethods);
	if (nstatics)
		buf_printf(out, "\t.statics = %s__statics,\n\t.nstatics = %d,\n", mc, nstatics);
	buf_printf(out, "\t.init = %s__initclass,\n};\n", mc);
	free(ms);
}

int emit_class_file(Program *p, const ClassFile *c, Buf *out)
{
	char *mc = mangle(c->name);
	Buf funcs = {0}, decls = {0}, tail = {0};
	int sites = 0, rc = 0;
	for (int i = 0; i < c->nmethods && rc == 0; i++) {
		const Method *m = &c->methods[i];
		if (m->flags & ACC_NATIVE) {
			fprintf(stderr, "j2c: %s.%s%s: native methods of translated classes are not supported\n", c->name, m->name, m->desc);
			rc = -1;
		} else if (m->code) {
			rc = emit_method(p, c, m, &funcs, &decls, &sites);
		}
	}
	emit_descriptor(p, c, mc, &tail);
	buf_printf(out, "/* %s: translated from the class file by j2c. Generated: do not edit, do not commit. */\n", c->name);
	buf_put(out, "#include \"j2c_game.h\"\n\n");
	emit_statics(c, mc, out);
	buf_put(out, decls.s ? decls.s : "");
	buf_put(out, funcs.s ? funcs.s : "");
	buf_printf(out, "\n%s", tail.s);
	buf_free(&funcs);
	buf_free(&decls);
	buf_free(&tail);
	free(mc);
	return rc;
}
