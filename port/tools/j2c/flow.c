/*
 * flow.c - stack type inference over the control-flow graph of a method (worklist algorithm).
 * Source: JVM specification (Java SE 8), 4.10.2 (verification by type inference) and chapter 6 (stack
 * effect of each instruction). Reliability: certain. jsr / ret and invokedynamic are not supported
 * (CLDC compilers do not emit them for the games of interest; the translator stops with an error).
 */
#include "flow.h"
#include "optable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void flow_shuffle(uint8_t op, int *consume, const char **pattern)
{
	static const struct {
		uint8_t op;
		int consume;
		const char *pattern;
	} t[] = {
		{OP_POP, 1, ""}, {OP_POP2, 2, ""}, {OP_DUP, 1, "11"}, {OP_DUP_X1, 2, "121"}, {OP_DUP_X2, 3, "1321"},
		{OP_DUP2, 2, "2121"}, {OP_DUP2_X1, 3, "21321"}, {OP_DUP2_X2, 4, "214321"}, {OP_SWAP, 2, "12"},
	};
	for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++)
		if (t[i].op == op) {
			*consume = t[i].consume;
			*pattern = t[i].pattern;
			return;
		}
	*consume = 0;
	*pattern = "";
}

static char ldc_kind(const ClassFile *c, int idx)
{
	switch (c->cp[idx].tag) {
	case CP_INTEGER: return 'I';
	case CP_FLOAT: return 'F';
	case CP_LONG: return 'J';
	case CP_DOUBLE: return 'D';
	default: return 'A';
	}
}

/* Pops and push of member instructions (fields and invokes). */
static void member_effect(const ClassFile *c, uint8_t op, int idx, Effect *e)
{
	const char *cls, *name, *desc;
	cp_member(c, idx, &cls, &name, &desc);
	char ret = 'V';
	int n = 0;
	if (op == OP_GETFIELD || op == OP_PUTFIELD)
		e->pops[n++] = 'A';
	if (op == OP_PUTSTATIC || op == OP_PUTFIELD)
		e->pops[n++] = desc_kind(desc);
	else if (op == OP_GETSTATIC || op == OP_GETFIELD)
		e->push = desc_kind(desc);
	if (op >= OP_INVOKEVIRTUAL && op <= OP_INVOKEINTERFACE) {
		if (op != OP_INVOKESTATIC)
			e->pops[n++] = 'A';
		n += desc_args(desc, e->pops + n, 255 - n, &ret);
		e->push = ret == 'V' ? 0 : ret;
	}
	e->pops[n] = 0;
}

static const char kind_of_slot_op[5] = {'I', 'J', 'F', 'D', 'A'};

/* Loads, stores, returns and other instructions that are not in the table. */
static int other_effect(const ClassFile *c, const uint8_t *code, uint32_t pc, Effect *e)
{
	uint8_t op = code[pc];
	if (op == OP_WIDE)
		op = code[pc + 1];
	if (op == OP_BIPUSH || op == OP_SIPUSH)
		e->push = 'I';
	else if (op == OP_LDC)
		e->push = ldc_kind(c, code[pc + 1]);
	else if (op == OP_LDC_W || op == OP_LDC2_W)
		e->push = ldc_kind(c, op_u2(code + pc + 1));
	else if (op >= OP_ILOAD && op <= OP_ALOAD)
		e->push = kind_of_slot_op[op - OP_ILOAD];
	else if (op >= OP_ILOAD_0 && op <= OP_ALOAD_3)
		e->push = kind_of_slot_op[(op - OP_ILOAD_0) / 4];
	else if (op >= OP_ISTORE && op <= OP_ASTORE)
		e->pops[0] = kind_of_slot_op[op - OP_ISTORE];
	else if (op >= OP_ISTORE_0 && op <= OP_ASTORE_3)
		e->pops[0] = kind_of_slot_op[(op - OP_ISTORE_0) / 4];
	else if (op >= OP_IRETURN && op < OP_RETURN)
		e->pops[0] = kind_of_slot_op[op - OP_IRETURN];
	else if (op == OP_TABLESWITCH || op == OP_LOOKUPSWITCH)
		e->pops[0] = 'I';
	else if (op >= OP_GETSTATIC && op <= OP_INVOKEINTERFACE)
		member_effect(c, op, op_u2(code + pc + 1), e);
	else if (op == OP_NEW)
		e->push = 'A';
	else if (op == OP_NEWARRAY || op == OP_ANEWARRAY)
		strcpy(e->pops, "I"), e->push = 'A';
	else if (op == OP_MULTIANEWARRAY) {
		memset(e->pops, 'I', code[pc + 3]);
		e->push = 'A';
	} else if (op == OP_CHECKCAST)
		strcpy(e->pops, "A"), e->push = 'A';
	else if (op == OP_INSTANCEOF)
		strcpy(e->pops, "A"), e->push = 'I';
	else if (op == OP_ATHROW || op == OP_MONITORENTER || op == OP_MONITOREXIT)
		e->pops[0] = 'A';
	else if (!(op == OP_NOP || op == OP_IINC || op == OP_GOTO || op == OP_GOTO_W || op == OP_RETURN))
		return -1;
	return 0;
}

/* Effect of the instruction at pc; returns -1 for an unsupported instruction. */
static int flow_effect(const ClassFile *c, const Method *m, uint32_t pc, Effect *e)
{
	uint8_t op = m->code[pc];
	memset(e, 0, sizeof(*e));
	const OpInfo *oi = &op_info[op];
	if (oi->flags & OPF_TABLE) {
		strcpy(e->pops, oi->pops);
		e->push = oi->push;
		return 0;
	}
	if (op >= OP_POP && op <= OP_SWAP) {
		e->shuffle = 1;
		return 0;
	}
	return other_effect(c, m->code, pc, e);
}

/* Applies the effect to the types t (depth *d). Returns -1 on a stack error. */
static int apply(const Method *m, uint8_t op, const Effect *e, char *t, int *d)
{
	if (e->shuffle) {
		int consume;
		const char *pat;
		flow_shuffle(op, &consume, &pat);
		if (*d < consume)
			return -1;
		char src[4];
		memcpy(src, t + *d - consume, (size_t)consume);
		*d -= consume;
		for (const char *p = pat; *p; p++)
			t[(*d)++] = src[consume - (*p - '0')];
		return *d <= m->max_stack ? 0 : -1;
	}
	for (int i = (int)strlen(e->pops) - 1; i >= 0; i--) {
		char k = e->pops[i];
		int w = (k == 'J' || k == 'D') ? 2 : 1;
		*d -= w;
		if (*d < 0 || t[*d] != k)
			return -1;
	}
	if (e->push) {
		t[(*d)++] = e->push;
		if (e->push == 'J' || e->push == 'D')
			t[(*d)++] = (char)(e->push + 32);
	}
	return *d <= m->max_stack ? 0 : -1;
}

/* Merges a state into pc; returns 1 when pc must be (re)visited, -1 on a depth mismatch. */
static int merge(Flow *f, uint32_t pc, const char *t, int d)
{
	if (f->depth[pc] < 0) {
		f->depth[pc] = (int16_t)d;
		f->types[pc] = xcalloc((size_t)d + 1, 1);
		memcpy(f->types[pc], t, (size_t)d);
		return 1;
	}
	if (f->depth[pc] != d)
		return -1;
	int changed = 0;
	for (int i = 0; i < d; i++)
		if (f->types[pc][i] != t[i] && f->types[pc][i] != 'T') {
			f->types[pc][i] = 'T';
			changed = 1;
		}
	return changed;
}

/* Room for the successors of the instruction at pc, the next instruction included: a switch has one target per 4
 * bytes of its length at most (tableswitch 4 per case, lookupswitch 8, plus the default). */
static size_t max_successors(const uint8_t *code, uint32_t pc)
{
	return (size_t)op_length(code, pc) / 4 + 2;
}

/* Successors of the instruction at pc (branch targets first), into out (max_successors entries). Returns the count;
 * *falls = 1 when it can also continue with the next instruction. */
static int successors(const uint8_t *code, uint32_t pc, uint32_t *out, int *falls)
{
	uint8_t op = code[pc];
	int n = 0;
	*falls = 1;
	if ((op_info[op].flags & OPF_BRANCH) || op == OP_GOTO) {
		out[n++] = (uint32_t)((int32_t)pc + op_s2(code + pc + 1));
		*falls = op != OP_GOTO;
	} else if (op == OP_GOTO_W) {
		out[n++] = (uint32_t)((int32_t)pc + op_s4(code + pc + 1));
		*falls = 0;
	} else if (op == OP_TABLESWITCH || op == OP_LOOKUPSWITCH) {
		uint32_t p = (pc + 4) & ~3u;
		out[n++] = (uint32_t)((int32_t)pc + op_s4(code + p));
		int count = op == OP_TABLESWITCH ? op_s4(code + p + 8) - op_s4(code + p + 4) + 1 : op_s4(code + p + 4);
		int stride = op == OP_TABLESWITCH ? 4 : 8, first = op == OP_TABLESWITCH ? 12 : 12;
		for (int i = 0; i < count; i++)
			out[n++] = (uint32_t)((int32_t)pc + op_s4(code + p + (uint32_t)first + (uint32_t)(i * stride)));
		*falls = 0;
	} else if ((op >= OP_IRETURN && op <= OP_RETURN) || op == OP_ATHROW) {
		*falls = 0;
	}
	return n;
}

/* Queues the exception handlers that cover pc. */
static int visit_handlers(const Method *m, Flow *f, uint32_t pc, uint32_t *work, int *nwork)
{
	for (int i = 0; i < m->nexc; i++) {
		const ExcEntry *x = &m->exc[i];
		if (pc < x->start || pc >= x->end)
			continue;
		int r = merge(f, x->handler, "A", 1);
		if (r < 0)
			return -1;
		f->target[x->handler] = 1;
		if (r)
			work[(*nwork)++] = x->handler;
	}
	return 0;
}

/* The state after the instruction at pc (in t, room for max_stack words and the pushes checked after them) flows
 * to its handlers and successors. */
static int visit_in(const ClassFile *c, const Method *m, Flow *f, uint32_t pc, uint32_t *work, int *nwork, char *t)
{
	int d = f->depth[pc];
	Effect e;
	memcpy(t, f->types[pc], (size_t)d);
	if (op_length(m->code, pc) == 0 || flow_effect(c, m, pc, &e) < 0 || apply(m, m->code[pc], &e, t, &d) < 0)
		return -1;
	if (visit_handlers(m, f, pc, work, nwork) < 0)
		return -1;
	uint32_t *succ = xcalloc(max_successors(m->code, pc), sizeof(uint32_t));
	int falls, n = successors(m->code, pc, succ, &falls), rc = 0;
	if (falls)
		succ[n++] = pc + (uint32_t)op_length(m->code, pc);
	for (int i = 0; i < n && rc == 0; i++) {
		if (succ[i] >= m->code_len) {
			rc = -1;
			break;
		}
		if (i < n - falls)
			f->target[succ[i]] = 1;
		int r = merge(f, succ[i], t, d);
		if (r < 0)
			rc = -1;
		else if (r)
			work[(*nwork)++] = succ[i];
	}
	free(succ);
	return rc;
}

static int visit(const ClassFile *c, const Method *m, Flow *f, uint32_t pc, uint32_t *work, int *nwork)
{
	char *t = xcalloc((size_t)m->max_stack + 8, 1); /* a push of 2 words or dup2_x2 can pass max_stack before apply checks */
	int rc = visit_in(c, m, f, pc, work, nwork, t);
	free(t);
	return rc;
}

int flow_analyze(const ClassFile *c, const Method *m, Flow *f)
{
	f->len = m->code_len;
	f->depth = xcalloc(m->code_len, sizeof(int16_t));
	f->types = xcalloc(m->code_len, sizeof(char *));
	f->target = xcalloc(m->code_len, 1);
	for (uint32_t i = 0; i < m->code_len; i++)
		f->depth[i] = -1;
	/* every visit can queue at most one entry per successor and handler: the worklist grows before it */
	size_t cap = (size_t)m->code_len * 4 + 1024;
	uint32_t *work = xcalloc(cap, sizeof(uint32_t));
	int nwork = 0;
	merge(f, 0, "", 0);
	work[nwork++] = 0;
	while (nwork > 0) {
		uint32_t pc = work[--nwork];
		while ((size_t)nwork + max_successors(m->code, pc) + (size_t)m->nexc > cap) {
			cap *= 2;
			work = xrealloc(work, cap * sizeof(uint32_t));
		}
		if (visit(c, m, f, pc, work, &nwork) < 0) {
			fprintf(stderr, "j2c: %s.%s%s: unsupported or inconsistent bytecode at pc %u (%s)\n", c->name, m->name, m->desc, pc,
				op_info[m->code[pc]].name ? op_info[m->code[pc]].name : "?");
			free(work);
			return -1;
		}
	}
	free(work);
	return 0;
}

void flow_free(Flow *f)
{
	for (uint32_t i = 0; i < f->len; i++)
		free(f->types[i]);
	free(f->types);
	free(f->depth);
	free(f->target);
	memset(f, 0, sizeof(*f));
}
