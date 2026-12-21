/*
 * emit_obj.c - C for the instructions on objects: static and instance fields, the four invokes, new,
 * arrays, athrow, checkcast, instanceof, monitors. Calls to translated methods are direct when the target is
 * known (static, special, private or final); other virtual and interface calls go through an RtSite
 * (monomorphic inline cache, docs/ENGINE.md). Source: JVM specification (Java SE 8), chapter 6. Reliability: certain.
 */
#include "emit.h"
#include "optable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *class_expr(Emit *e, const char *name)
{
	if (name[0] == '[') {
		const char *el = name + 1;
		char *inner;
		if (*el == '[')
			inner = class_expr(e, el);
		else if (*el == 'L') {
			char *cls = xstrdup(el + 1);
			cls[strlen(cls) - 1] = 0;
			inner = class_expr(e, cls);
			free(cls);
		} else
			inner = fmt("&rt_prim_%c", *el);
		char *r = fmt("rt_array_of(%s)", inner);
		free(inner);
		return r;
	}
	if (!prog_is_game(e->p, name))
		prog_add_ext(e->p, EXT_CLASS, name, "", "");
	char *m = mangle(name), *r = fmt("&%s__class", m);
	free(m);
	return r;
}

/* Is cls the current class or one of its superclasses (already initialized while this code runs)? */
static int initialized_here(const Emit *e, const char *cls)
{
	for (const ClassFile *c = e->c; c; c = c->super ? prog_find(e->p, c->super) : NULL)
		if (strcmp(c->name, cls) == 0)
			return 1;
	return 0;
}

static void emit_clinit_check(Emit *e, const char *cls)
{
	if (!prog_is_game(e->p, cls) || initialized_here(e, cls))
		return;
	char *m = mangle(cls);
	emit_line(e, "if (rt_init_class(&%s__class)) %s;", m, xjump(e));
	free(m);
}

/* C name of a field of a system class: f_<mangled name>. */
static char *ext_field_cname(const char *name)
{
	char *m = mangle(name), *r = fmt("f_%s", m);
	free(m);
	return r;
}

static int emit_field(Emit *e, uint8_t op, int idx)
{
	const char *cls, *name, *desc;
	cp_member(e->c, idx, &cls, &name, &desc);
	const Field *f = NULL;
	ClassFile *owner = prog_field_owner(e->p, cls, name, desc, &f);
	char kind = desc_kind(desc), *lv;
	int is_static = op == OP_GETSTATIC || op == OP_PUTSTATIC, is_get = op == OP_GETSTATIC || op == OP_GETFIELD;
	int vw = is_get ? e->depth : e->depth - ((kind == 'J' || kind == 'D') ? 2 : 1);
	int ow = is_static ? -1 : (is_get ? e->depth - 1 : vw - 1);
	char *mo = mangle(owner ? owner->name : cls);
	char *fname = owner ? game_field_cname(owner, name, desc) : ext_field_cname(name);
	if (!owner)
		prog_add_ext(e->p, is_static ? EXT_STATIC_FIELD : EXT_INSTANCE_FIELD, cls, name, desc);
	if (is_static) {
		if (owner)
			emit_clinit_check(e, owner->name);
		lv = fmt("%s__s_%s", mo, fname + 2);
	} else {
		char obj[24];
		snprintf(obj, sizeof(obj), "%s", svar(e, ow, 'A'));
		emit_line(e, "if (rt_nchk(%s)) %s;", obj, xjump(e));
		lv = fmt("((struct %s *)%s)->%s", mo, obj, fname);
	}
	if (is_get)
		emit_line(e, "%s = %s;", svar(e, is_static ? vw : ow, kind), lv);
	else
		emit_line(e, "%s = %s;", lv, svar(e, vw, kind));
	free(lv);
	free(mo);
	free(fname);
	return 1;
}

/* Argument list "s[1], si2, sj3" for the words of a call; returns the word of the receiver or first argument. */
static int call_args(Emit *e, const char *desc, int has_self, Buf *args)
{
	char kinds[256];
	int n = desc_args(desc, kinds, 256, NULL);
	int w = e->depth - desc_arg_words(desc) - (has_self ? 1 : 0), base = w;
	buf_put(args, "");
	if (has_self) {
		buf_put(args, svar(e, w++, 'A'));
	}
	for (int i = 0; i < n; i++) {
		buf_printf(args, "%s%s", args->len ? ", " : "", svar(e, w, kinds[i]));
		w += (kinds[i] == 'J' || kinds[i] == 'D') ? 2 : 1;
	}
	return base;
}

static void emit_call(Emit *e, const char *callee, const char *desc, int base, const Buf *args)
{
	char ret;
	char kinds[256];
	desc_args(desc, kinds, 256, &ret);
	if (ret == 'V')
		emit_line(e, "%s(%s);", callee, args->s);
	else
		emit_line(e, "%s = %s(%s);", svar(e, base, ret), callee, args->s);
	emit_line(e, "if (rt_exc) %s;", xjump(e));
}

/* Target of a direct call, or NULL when the call must be dispatched at run time. */
static char *direct_target(Emit *e, uint8_t op, const char *cls, const char *name, const char *desc)
{
	const char *ext = NULL;
	ClassFile *owner = prog_method_owner(e->p, cls, name, desc, &ext);
	if (owner) {
		const Method *m = NULL;
		for (int i = 0; i < owner->nmethods; i++)
			if (strcmp(owner->methods[i].name, name) == 0 && strcmp(owner->methods[i].desc, desc) == 0)
				m = &owner->methods[i];
		int fixed = (m->flags & (ACC_PRIVATE | ACC_FINAL | ACC_STATIC)) || (owner->flags & ACC_FINAL) || op != OP_INVOKEVIRTUAL;
		if (op == OP_INVOKEINTERFACE || !fixed)
			return NULL;
		if (op == OP_INVOKESTATIC)
			emit_clinit_check(e, owner->name);
		return game_method_cname(owner, name, desc);
	}
	if (op == OP_INVOKEVIRTUAL || op == OP_INVOKEINTERFACE) {
		/* a method declared by a translated class or interface is found at run time in translated code */
		if (!prog_declares(e->p, cls, name, desc))
			prog_add_ext(e->p, EXT_VIRTUAL_METHOD, ext, name, desc);
		return NULL;
	}
	prog_add_ext(e->p, op == OP_INVOKESTATIC ? EXT_STATIC_METHOD : EXT_SPECIAL_METHOD, ext, name, desc);
	return mangle_method(ext, name, desc);
}

/* Runtime class of an invokespecial that is not a constructor (super.m() of a game class extending a runtime class),
 * or NULL. The method may be inherited from a superclass of that class in the runtime, so it is looked up there at run
 * time (rt_special_fn) and not called by the C name of the class named in the bytecode. */
static const char *special_ext(Emit *e, uint8_t op, const char *cls, const char *name, const char *desc)
{
	const char *ext = NULL;
	if (op != OP_INVOKESPECIAL || strcmp(name, "<init>") == 0 || prog_method_owner(e->p, cls, name, desc, &ext) || !ext)
		return NULL;
	prog_add_ext(e->p, EXT_SPECIAL_METHOD, ext, name, desc);
	return ext;
}

static int emit_invoke(Emit *e, uint8_t op, int idx)
{
	const char *cls, *name, *desc;
	cp_member(e->c, idx, &cls, &name, &desc);
	int has_self = op != OP_INVOKESTATIC;
	const char *sext = special_ext(e, op, cls, name, desc);
	char *target = sext ? NULL : direct_target(e, op, cls, name, desc);
	Buf args = {0};
	int base = call_args(e, desc, has_self, &args);
	if (sext) {
		int site = (*e->site_counter)++;
		buf_printf(e->decls, "static RtSite site%d = {\"%s\", \"%s\", NULL, NULL};\n", site, name, desc);
		e->uses_fn = 1;
		char *ce = class_expr(e, sext), *proto = method_proto("(*)", desc, 0, 0), *callee = fmt("((%s)fn)", proto);
		emit_line(e, "if (rt_nchk(%s)) %s;", svar(e, base, 'A'), xjump(e));
		emit_line(e, "fn = rt_special_fn(%s, &site%d);", ce, site);
		emit_call(e, callee, desc, base, &args);
		free(ce);
		free(proto);
		free(callee);
	} else if (target) {
		if (has_self && strcmp(name, "<init>") != 0)
			emit_line(e, "if (rt_nchk(%s)) %s;", svar(e, base, 'A'), xjump(e));
		emit_call(e, target, desc, base, &args);
	} else {
		int site = (*e->site_counter)++;
		buf_printf(e->decls, "static RtSite site%d = {\"%s\", \"%s\", NULL, NULL};\n", site, name, desc);
		e->uses_fn = 1;
		emit_line(e, "if (!(fn = rt_vfn(%s, &site%d))) %s;", svar(e, base, 'A'), site, xjump(e));
		char *proto = method_proto("(*)", desc, 0, 0);
		char *callee = fmt("((%s)fn)", proto);
		emit_call(e, callee, desc, base, &args);
		free(proto);
		free(callee);
	}
	free(target);
	buf_free(&args);
	return 1;
}

static int emit_new(Emit *e, uint8_t op, const uint8_t *code)
{
	const char *x;
	char *ce;
	if (op == OP_NEW) {
		const char *cls = cp_class_name(e->c, op_u2(code + 1));
		emit_clinit_check(e, cls);
		ce = class_expr(e, cls);
		emit_line(e, "%s = rt_new(%s);", svar(e, e->depth, 'A'), ce);
	} else if (op == OP_NEWARRAY) {
		static const char prim[12] = {0, 0, 0, 0, 'Z', 'C', 'F', 'D', 'B', 'S', 'I', 'J'};
		if (code[1] < 4 || code[1] > 11)
			return -1;
		ce = fmt("rt_array_of(&rt_prim_%c)", prim[code[1]]);
		emit_line(e, "%s = rt_new_array(%s, %s);", svar(e, e->depth - 1, 'A'), ce, svar(e, e->depth - 1, 'I'));
	} else {
		char *el = class_expr(e, cp_class_name(e->c, op_u2(code + 1)));
		ce = fmt("rt_array_of(%s)", el);
		free(el);
		emit_line(e, "%s = rt_new_array(%s, %s);", svar(e, e->depth - 1, 'A'), ce, svar(e, e->depth - 1, 'I'));
	}
	x = xjump(e);
	emit_line(e, "if (rt_exc) %s;", x);
	free(ce);
	return 1;
}

static int emit_multi(Emit *e, const uint8_t *code)
{
	int n = code[3], base = e->depth - n;
	char *ce = class_expr(e, cp_class_name(e->c, op_u2(code + 1)));
	Buf dims = {0};
	for (int i = 0; i < n; i++)
		buf_printf(&dims, "%s%s", i ? ", " : "", svar(e, base + i, 'I'));
	emit_line(e, "{ jint dims[%d] = {%s}; %s = rt_new_multi(%s, dims, %d); }", n, dims.s, svar(e, base, 'A'), ce, n);
	emit_line(e, "if (rt_exc) %s;", xjump(e));
	buf_free(&dims);
	free(ce);
	return 1;
}

static int emit_typeop(Emit *e, uint8_t op, const uint8_t *code)
{
	char obj[24];
	snprintf(obj, sizeof(obj), "%s", svar(e, e->depth - 1, 'A'));
	if (op == OP_ATHROW) {
		emit_line(e, "rt_throw(%s); %s;", obj, xjump(e));
		return 1;
	}
	if (op == OP_MONITORENTER || op == OP_MONITOREXIT) {
		emit_line(e, "if (rt_nchk(%s)) %s;", obj, xjump(e));
		return 1;
	}
	char *ce = class_expr(e, cp_class_name(e->c, op_u2(code + 1)));
	if (op == OP_CHECKCAST)
		emit_line(e, "if (rt_cast(%s, %s)) %s;", obj, ce, xjump(e));
	else
		emit_line(e, "%s = %s != NULL && rt_instanceof(%s, %s);", svar(e, e->depth - 1, 'I'), obj, obj, ce);
	free(ce);
	return 1;
}

int emit_object(Emit *e)
{
	const uint8_t *code = e->m->code + e->pc;
	uint8_t op = code[0];
	if (op >= OP_GETSTATIC && op <= OP_PUTFIELD)
		return emit_field(e, op, op_u2(code + 1));
	if (op >= OP_INVOKEVIRTUAL && op <= OP_INVOKEINTERFACE)
		return emit_invoke(e, op, op_u2(code + 1));
	if (op == OP_NEW || op == OP_NEWARRAY || op == OP_ANEWARRAY)
		return emit_new(e, op, code);
	if (op == OP_MULTIANEWARRAY)
		return emit_multi(e, code);
	if (op == OP_ATHROW || op == OP_CHECKCAST || op == OP_INSTANCEOF || op == OP_MONITORENTER || op == OP_MONITOREXIT)
		return emit_typeop(e, op, code);
	return -1;
}
