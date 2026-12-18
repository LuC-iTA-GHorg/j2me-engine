/*
 * emit_ops.c - C for the instructions that do not touch objects through the constant pool: table opcodes
 * (arithmetic, conversions, comparisons, array elements), constants, loads and stores, iinc, stack shuffles,
 * branches, switches and returns. Source: JVM specification (Java SE 8), chapter 6. Reliability: certain.
 */
#include "emit.h"
#include "optable.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Word index of each popped operand (deepest first) for the pops kinds; returns the base word. */
static int operand_words(const Emit *e, const char *pops, int *words)
{
	int w = e->depth;
	for (int i = (int)strlen(pops) - 1; i >= 0; i--) {
		w -= (pops[i] == 'J' || pops[i] == 'D') ? 2 : 1;
		words[i] = w;
	}
	return w;
}

/* Replaces %0 %1 %2 in tmpl with the operand names. */
static char *expand(const char *tmpl, char names[][24])
{
	Buf b = {0};
	buf_put(&b, "");
	for (const char *t = tmpl; *t; t++) {
		if (*t == '%' && t[1] >= '0' && t[1] <= '2') {
			buf_put(&b, names[t[1] - '0']);
			t++;
		} else {
			char c[2] = {*t, 0};
			buf_put(&b, c);
		}
	}
	return b.s;
}

static void emit_table(Emit *e, const OpInfo *oi)
{
	int words[4];
	char names[3][24];
	int base = operand_words(e, oi->pops, words);
	for (int i = 0; oi->pops[i]; i++)
		snprintf(names[i], 24, "%s", svar(e, words[i], oi->pops[i]));
	if (oi->flags & OPF_ACHK)
		emit_line(e, "if (rt_achk(%s, %s)) %s;", names[0], names[1], xjump(e));
	if (oi->flags & OPF_ASCHK)
		emit_line(e, "if (rt_aschk(%s, %s, %s)) %s;", names[0], names[1], names[2], xjump(e));
	if (oi->flags & OPF_NCHK)
		emit_line(e, "if (rt_nchk(%s)) %s;", names[0], xjump(e));
	if (oi->flags & OPF_DIV0)
		emit_line(e, "if (%s == 0) { rt_throw_div0(); %s; }", names[1], xjump(e));
	char *x = expand(oi->tmpl, names);
	if (oi->flags & OPF_BRANCH)
		emit_line(e, "if (%s) goto L%d;", x, (int)e->pc + op_s2(e->m->code + e->pc + 1));
	else if (oi->push)
		emit_line(e, "%s = %s;", svar(e, base, oi->push), x);
	else
		emit_line(e, "%s", x);
	free(x);
}

static char *int_lit(int32_t v)
{
	return v == INT32_MIN ? xstrdup("(-2147483647 - 1)") : fmt("%d", v);
}

static char *float_lit(uint32_t bits)
{
	union { uint32_t u; float f; } v = {bits};
	char tmp[48];
	if (isfinite(v.f)) {
		snprintf(tmp, sizeof(tmp), "%.9g", v.f);
		union { uint32_t u; float f; } back;
		back.f = strtof(tmp, NULL);
		if (back.u == bits)
			return fmt("%s%sf", tmp, strpbrk(tmp, ".en") ? "" : ".0");
	}
	return fmt("rt_f32bits(0x%08xu)", bits);
}

static char *double_lit(uint64_t bits)
{
	union { uint64_t u; double d; } v = {bits};
	char tmp[48];
	if (isfinite(v.d)) {
		snprintf(tmp, sizeof(tmp), "%.17g", v.d);
		union { uint64_t u; double d; } back;
		back.d = strtod(tmp, NULL);
		if (back.u == bits)
			return fmt("%s%s", tmp, strpbrk(tmp, ".en") ? "" : ".0");
	}
	return fmt("rt_f64bits(UINT64_C(0x%016llx))", (unsigned long long)bits);
}

static char *long_lit(uint64_t bits)
{
	if (bits == 0x8000000000000000ull)
		return xstrdup("(-INT64_C(9223372036854775807) - 1)");
	return fmt("INT64_C(%lld)", (long long)bits);
}

char *const_expr(Program *p, const ClassFile *c, int idx, char *kind)
{
	const CpEntry *k = &c->cp[idx];
	*kind = 'I';
	if (k->tag == CP_INTEGER)
		return int_lit((int32_t)k->bits);
	if (k->tag == CP_FLOAT)
		return *kind = 'F', float_lit(k->bits);
	if (k->tag == CP_LONG)
		return *kind = 'J', long_lit(k->bits64);
	if (k->tag == CP_DOUBLE)
		return *kind = 'D', double_lit(k->bits64);
	if (k->tag != CP_STRING)
		return NULL;
	const char *text = cp_utf8(c, k->a);
	char *com = comment_text(text, 60);
	char *v = fmt("j2c_lits[%d] /* \"%s\" */", prog_lit(p, text), com);
	free(com);
	*kind = 'A';
	return v;
}

static int emit_ldc(Emit *e, int idx)
{
	char kind;
	char *v = const_expr(e->p, e->c, idx, &kind);
	if (!v)
		return -1;
	emit_line(e, "%s = %s;", svar(e, e->depth, kind), v);
	free(v);
	return 1;
}

static const char slot_kinds[5] = {'I', 'J', 'F', 'D', 'A'};

static int emit_load_store(Emit *e, uint8_t op, const uint8_t *code)
{
	int wide = op == OP_WIDE, n;
	if (wide)
		op = code[1];
	int is_load = op <= OP_ALOAD_3;
	char kind;
	if ((op >= OP_ILOAD && op <= OP_ALOAD) || (op >= OP_ISTORE && op <= OP_ASTORE)) {
		kind = slot_kinds[op - (is_load ? OP_ILOAD : OP_ISTORE)];
		n = wide ? op_u2(code + 2) : code[1];
	} else {
		int rel = op - (is_load ? OP_ILOAD_0 : OP_ISTORE_0);
		kind = slot_kinds[rel / 4];
		n = rel % 4;
	}
	int w = is_load ? e->depth : e->depth - ((kind == 'J' || kind == 'D') ? 2 : 1);
	char sv[24];
	snprintf(sv, sizeof(sv), "%s", svar(e, w, kind));
	if (is_load)
		emit_line(e, "%s = %s;", sv, lvar(e, n, kind));
	else
		emit_line(e, "%s = %s;", lvar(e, n, kind), sv);
	return 1;
}

static int emit_iinc(Emit *e, const uint8_t *code)
{
	int wide = code[0] == OP_WIDE;
	int n = wide ? op_u2(code + 2) : code[1];
	int k = wide ? op_s2(code + 4) : (int8_t)code[2];
	const char *v = lvar(e, n, 'I');
	emit_line(e, "%s = rt_iadd(%s, %d);", v, v, k);
	return 1;
}

/* pop, pop2, dup*, swap: word moves through temporaries when sources and destinations overlap. */
static int emit_shuffle(Emit *e, uint8_t op)
{
	int consume;
	const char *pat;
	flow_shuffle(op, &consume, &pat);
	if (!*pat)
		return 1; /* pop, pop2: the words are simply left behind */
	int base = e->depth - consume, overlap = op != OP_DUP && op != OP_DUP2;
	Buf b = {0};
	buf_put(&b, overlap ? "{ " : "");
	for (int i = 0; overlap && i < consume; i++) {
		char t = e->types[base + i];
		if (t == 'j' || t == 'd' || t == 'T')
			continue;
		buf_printf(&b, "%s t%d = %s; ", ctype(t), i, svar(e, base + i, t));
	}
	int dst = overlap ? base : e->depth;
	const char *p = overlap ? pat : pat + consume;
	for (; *p; p++, dst++) {
		int src = consume - (*p - '0');
		char t = e->types[base + src];
		if (t == 'j' || t == 'd' || t == 'T')
			continue;
		if (overlap)
			buf_printf(&b, "%s = t%d; ", svar(e, dst, t), src);
		else
			buf_printf(&b, "%s = %s; ", svar(e, dst, t), svar(e, base + src, t));
	}
	buf_put(&b, overlap ? "}" : "");
	if (b.len > 0 && strcmp(b.s, "{ }") != 0)
		emit_line(e, "%s", b.s);
	buf_free(&b);
	return 1;
}

static int emit_switch(Emit *e, const uint8_t *code)
{
	uint32_t p = (e->pc + 4) & ~3u;
	const uint8_t *m = e->m->code;
	int pc = (int)e->pc;
	emit_line(e, "switch (%s) {", svar(e, e->depth - 1, 'I'));
	if (code[0] == OP_TABLESWITCH) {
		int32_t lo = op_s4(m + p + 4), hi = op_s4(m + p + 8);
		for (int64_t v = lo; v <= hi; v++) {
			char *lit = int_lit((int32_t)v);
			buf_printf(e->out, "\tcase %s: goto L%d;\n", lit, pc + op_s4(m + p + 12 + 4 * (uint32_t)(v - lo)));
			free(lit);
		}
	} else {
		int32_t n = op_s4(m + p + 4);
		for (int32_t i = 0; i < n; i++) {
			char *lit = int_lit(op_s4(m + p + 8 + 8 * (uint32_t)i));
			buf_printf(e->out, "\tcase %s: goto L%d;\n", lit, pc + op_s4(m + p + 12 + 8 * (uint32_t)i));
			free(lit);
		}
	}
	buf_printf(e->out, "\tdefault: goto L%d;\n\t}\n", pc + op_s4(m + p));
	return 1;
}

static int emit_return(Emit *e, uint8_t op)
{
	if (op == OP_RETURN) {
		emit_line(e, "rt_leave(&F); return;");
		return 1;
	}
	char kind = slot_kinds[op - OP_IRETURN];
	int w = e->depth - ((kind == 'J' || kind == 'D') ? 2 : 1);
	emit_line(e, "rt_leave(&F); return %s;", svar(e, w, kind));
	return 1;
}

/* Returns 1 when the instruction was generated, 0 when it is not one of these, -1 on error. */
int emit_simple(Emit *e)
{
	const uint8_t *code = e->m->code + e->pc;
	uint8_t op = code[0], real = op == OP_WIDE ? code[1] : op;
	const OpInfo *oi = &op_info[op];
	if (oi->flags & OPF_TABLE) {
		emit_table(e, oi);
		return 1;
	}
	if (op == OP_NOP)
		return 1;
	if (op == OP_BIPUSH || op == OP_SIPUSH) {
		emit_line(e, "%s = %d;", svar(e, e->depth, 'I'), op == OP_BIPUSH ? (int8_t)code[1] : op_s2(code + 1));
		return 1;
	}
	if (op == OP_LDC)
		return emit_ldc(e, code[1]);
	if (op == OP_LDC_W || op == OP_LDC2_W)
		return emit_ldc(e, op_u2(code + 1));
	if ((real >= OP_ILOAD && real <= OP_ALOAD_3) || (real >= OP_ISTORE && real <= OP_ASTORE_3))
		return emit_load_store(e, op, code);
	if (real == OP_IINC)
		return emit_iinc(e, code);
	if (op >= OP_POP && op <= OP_SWAP)
		return emit_shuffle(e, op);
	if (op == OP_GOTO || op == OP_GOTO_W) {
		int off = op == OP_GOTO ? op_s2(code + 1) : op_s4(code + 1);
		emit_line(e, "goto L%d;", (int)e->pc + off);
		return 1;
	}
	if (op == OP_TABLESWITCH || op == OP_LOOKUPSWITCH)
		return emit_switch(e, code);
	if (op >= OP_IRETURN && op <= OP_RETURN)
		return emit_return(e, op);
	return 0;
}
