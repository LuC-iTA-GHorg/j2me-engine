/*
 * emit_method.c - one C function per Java method: prologue (GC frame, parameters), one statement group per
 * bytecode instruction with labels L<pc> on branch targets, exception dispatch blocks X<n> and UNWIND.
 * Design (pending-exception codes, explicit GC frames): docs/ENGINE.md. Reliability: certain.
 */
#include "emit.h"
#include "optable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int kind_index(char kind)
{
	switch (kind) {
	case 'I': return K_I;
	case 'J': return K_J;
	case 'F': return K_F;
	case 'D': return K_D;
	default: return K_A;
	}
}

static const char *const kprefix = "ijfda";

const char *svar(Emit *e, int w, char kind)
{
	static char buf[8][24];
	static int slot;
	char *b = buf[slot++ & 7];
	int k = kind_index(kind);
	e->used_s[k][w] = 1;
	if (k == K_A)
		snprintf(b, 24, "s[%d]", w);
	else
		snprintf(b, 24, "s%c%d", kprefix[k], w);
	return b;
}

const char *lvar(Emit *e, int n, char kind)
{
	static char buf[8][24];
	static int slot;
	char *b = buf[slot++ & 7];
	int k = kind_index(kind);
	e->used_l[k][n] = 1;
	if (k == K_A)
		snprintf(b, 24, "l[%d]", n);
	else
		snprintf(b, 24, "%c%d", kprefix[k], n);
	return b;
}

const char *xjump(Emit *e)
{
	static char buf[24];
	int list[64], n = 0;
	for (int i = 0; i < e->m->nexc && n < 63; i++)
		if (e->pc >= e->m->exc[i].start && e->pc < e->m->exc[i].end)
			list[n++] = i;
	if (n == 0) {
		e->uses_unwind = 1;
		return "goto UNWIND";
	}
	int s = 0;
	for (; s < e->nsets; s++)
		if (e->sets[s][0] == n && memcmp(&e->sets[s][1], list, sizeof(int) * (size_t)n) == 0)
			break;
	if (s == e->nsets) {
		e->sets[s][0] = n;
		memcpy(&e->sets[s][1], list, sizeof(int) * (size_t)n);
		e->nsets++;
	}
	e->set_used[s] = 1;
	snprintf(buf, sizeof(buf), "goto X%d", s);
	return buf;
}

void emit_line(Emit *e, const char *f, ...)
{
	va_list ap;
	va_start(ap, f);
	char *s;
	int n = vsnprintf(NULL, 0, f, ap);
	va_end(ap);
	s = malloc((size_t)n + 1);
	va_start(ap, f);
	vsnprintf(s, (size_t)n + 1, f, ap);
	va_end(ap);
	uint8_t op = e->m->code[e->pc];
	buf_printf(e->out, "\t%s /* %u: %s */\n", s, e->pc, op_info[op].name);
	free(s);
}

/* Exception dispatch blocks: the pending exception goes to the first handler whose class matches. */
static void emit_dispatch(Emit *e)
{
	for (int s = 0; s < e->nsets; s++) {
		if (!e->set_used[s])
			continue;
		buf_printf(e->out, "X%d:\n", s);
		for (int k = 1; k <= e->sets[s][0]; k++) {
			const ExcEntry *x = &e->m->exc[e->sets[s][k]];
			e->used_s[K_A][0] = 1;
			if (x->catch_type == 0) {
				buf_printf(e->out, "\ts[0] = rt_catch();\n\tgoto L%u;\n", x->handler);
				break;
			}
			char *ce = class_expr(e, cp_class_name(e->c, x->catch_type));
			buf_printf(e->out, "\tif (rt_instanceof(rt_exc, %s)) {\n\t\ts[0] = rt_catch();\n\t\tgoto L%u;\n\t}\n", ce, x->handler);
			free(ce);
			if (k == e->sets[s][0]) {
				e->uses_unwind = 1;
				buf_put(e->out, "\tgoto UNWIND;\n");
			}
		}
	}
}

static int emit_body(Emit *e)
{
	for (uint32_t pc = 0; pc < e->m->code_len; pc++) {
		if (e->fl.depth[pc] < 0)
			continue;
		if (e->fl.target[pc])
			buf_printf(e->out, "L%u:;\n", pc);
		e->pc = pc;
		e->depth = e->fl.depth[pc];
		e->types = e->fl.types[pc];
		int r = emit_simple(e);
		if (r == 0)
			r = emit_object(e);
		if (r <= 0) {
			fprintf(stderr, "j2c: %s.%s%s: cannot translate pc %u (%s)\n", e->c->name, e->m->name, e->m->desc, pc,
				op_info[e->m->code[pc]].name ? op_info[e->m->code[pc]].name : "?");
			return -1;
		}
	}
	emit_dispatch(e);
	return 0;
}

static const char *zero_of(char kind)
{
	switch (kind) {
	case 'A': return "NULL";
	case 'F': return "0.0f";
	case 'D': return "0.0";
	default: return "0";
	}
}

/* Marks the locals that are parameters and returns the number of words they take. */
static int mark_params(Emit *e, int is_static)
{
	char kinds[256];
	int n = desc_args(e->m->desc, kinds, 256, NULL), w = 0;
	if (!is_static)
		e->param_l[K_A][w++] = 1;
	for (int i = 0; i < n; i++) {
		e->param_l[kind_index(kinds[i])][w] = 1;
		w += (kinds[i] == 'J' || kinds[i] == 'D') ? 2 : 1;
	}
	return w;
}

/* Declarations of the primitive stack words and locals that the body uses. */
static void emit_decls(Emit *e, Buf *b)
{
	static const char *const types[K_A] = {"jint", "jlong", "jfloat", "jdouble"};
	static const char *const zeros[K_A] = {"0", "0", "0.0f", "0.0"};
	int ms = e->m->max_stack, ml = e->m->max_locals;
	buf_printf(b, "\tjref l[%d] = {0}, s[%d] = {0};\n", ml ? ml : 1, ms ? ms : 1);
	for (int k = 0; k < K_A; k++) {
		for (int w = 0; w < ms; w++)
			if (e->used_s[k][w])
				buf_printf(b, "\t%s s%c%d = %s;\n", types[k], kprefix[k], w, zeros[k]);
		for (int n = 0; n < ml; n++)
			if (e->used_l[k][n] && !e->param_l[k][n])
				buf_printf(b, "\t%s %c%d = %s;\n", types[k], kprefix[k], n, zeros[k]);
	}
	if (e->uses_fn)
		buf_put(b, "\tRtFn fn = NULL;\n");
	buf_put(b, "\tRtFrame F;\n");
}

/* Frame link and copies of the reference parameters into the GC-visible locals. */
static void emit_prologue(Emit *e, Buf *b, int words)
{
	int ms = e->m->max_stack, ml = e->m->max_locals;
	char *raw = fmt("%s.%s%s", e->c->name, e->m->name, e->m->desc), *where = c_string(raw);
	free(raw);
	buf_printf(b, "\trt_enter(&F, l, %d, s, %d, %s);\n", ml ? ml : 1, ms ? ms : 1, where);
	free(where);
	for (int n = 0; n < words; n++) {
		if (e->param_l[K_A][n])
			buf_printf(b, "\tl[%d] = p%d;\n", n, n);
		for (int k = 0; k < K_A; k++)
			if (e->param_l[k][n] && !e->used_l[k][n])
				buf_printf(b, "\t(void)%c%d;\n", kprefix[k], n);
	}
}

static void emit_init(Emit *e, Program *p, const ClassFile *c, const Method *m)
{
	memset(e, 0, sizeof(*e));
	e->p = p;
	e->c = c;
	e->m = m;
	int ms = m->max_stack + 2, ml = m->max_locals + 2;
	for (int k = 0; k < K_COUNT; k++) {
		e->used_s[k] = xcalloc((size_t)ms, 1);
		e->used_l[k] = xcalloc((size_t)ml, 1);
		e->param_l[k] = xcalloc((size_t)ml, 1);
	}
	e->sets = xcalloc((size_t)m->code_len + 1, sizeof(*e->sets));
	e->set_used = xcalloc((size_t)m->code_len + 1, 1);
}

static void emit_done(Emit *e)
{
	for (int k = 0; k < K_COUNT; k++) {
		free(e->used_s[k]);
		free(e->used_l[k]);
		free(e->param_l[k]);
	}
	free(e->sets);
	free(e->set_used);
	flow_free(&e->fl);
}

int emit_method(Program *p, const ClassFile *c, const Method *m, Buf *out, Buf *decls, int *site_counter)
{
	Emit e;
	Buf body = {0}, head = {0};
	emit_init(&e, p, c, m);
	e.out = &body;
	e.decls = decls;
	e.site_counter = site_counter;
	int is_static = (m->flags & ACC_STATIC) != 0, rc = -1;
	char ret;
	char kinds[256];
	desc_args(m->desc, kinds, 256, &ret);
	int words = mark_params(&e, is_static);
	if (flow_analyze(c, m, &e.fl) == 0 && emit_body(&e) == 0) {
		char *cname = game_method_cname(c, m->name, m->desc);
		char *proto = method_proto(cname, m->desc, is_static, 1);
		buf_printf(out, "\n/* %s.%s%s */\n%s\n{\n", c->name, m->name, m->desc, proto);
		emit_decls(&e, &head);
		emit_prologue(&e, &head, words);
		buf_put(out, head.s);
		buf_put(out, body.s ? body.s : "");
		if (e.uses_unwind)
			buf_printf(out, "UNWIND:\n\trt_leave(&F);\n\treturn%s%s;\n", ret == 'V' ? "" : " ", ret == 'V' ? "" : zero_of(ret));
		buf_put(out, "}\n");
		free(cname);
		free(proto);
		rc = 0;
	}
	buf_free(&body);
	buf_free(&head);
	emit_done(&e);
	return rc;
}
