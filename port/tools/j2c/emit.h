/*
 * emit.h - state shared by the C code generators (method bodies, instructions, classes).
 * Naming of the generated C is described in docs/ENGINE.md ("Generated code"). Reliability: certain.
 */
#ifndef J2C_EMIT_H
#define J2C_EMIT_H

#include "classfile.h"
#include "flow.h"
#include "program.h"
#include "util.h"

enum { K_I, K_J, K_F, K_D, K_A, K_COUNT };

typedef struct {
	Program *p;
	const ClassFile *c;
	const Method *m;
	Flow fl;
	Buf *out;            /* body of the current function */
	Buf *decls;          /* file-scope declarations (call sites) */
	int *site_counter;   /* per generated file */
	uint8_t *used_s[K_COUNT]; /* stack words used per kind */
	uint8_t *used_l[K_COUNT]; /* locals used per kind */
	uint8_t *param_l[K_COUNT]; /* locals that are parameters */
	uint32_t pc;
	int depth;           /* stack words at the start of the instruction */
	const char *types;
	int uses_fn;         /* the function needs "RtFn fn" */
	int uses_unwind;
	int (*sets)[64];     /* distinct lists of covering handlers: sets[i][0] = count, then indices */
	int nsets;
	uint8_t *set_used;
} Emit;

int kind_index(char kind);
/* Name of stack word w (kind 'I' 'J' 'F' 'D' 'A'), or of local n; marks it used. */
const char *svar(Emit *e, int w, char kind);
const char *lvar(Emit *e, int n, char kind);
/* "goto X<n>" for the handlers covering the current pc, or "goto UNWIND". */
const char *xjump(Emit *e);
/* Appends one statement line with the pc and the opcode name as comment. */
void emit_line(Emit *e, const char *fmt, ...);

/* C expression for a class constant (array classes through rt_array_of); records external classes. */
char *class_expr(Emit *e, const char *name);
/* C name of a method of a translated class (adds the return type when two methods differ only by it). */
char *game_method_cname(const ClassFile *c, const char *name, const char *desc);
/* C name of a field of a translated class: f_<name> (or with the descriptor when the name is shared). */
char *game_field_cname(const ClassFile *c, const char *name, const char *desc);

/* C expression of an Integer, Float, Long, Double or String constant; *kind gets its kind. NULL otherwise. */
char *const_expr(Program *p, const ClassFile *c, int idx, char *kind);

/* Instruction generators: emit_ops.c (simple, stack, control) and emit_obj.c (objects, invokes). */
int emit_simple(Emit *e);
int emit_object(Emit *e);
/* Prototype of a method: "jint House_foo__II(jref p0, jint i1)" (with_names) or the bare types. */
char *method_proto(const char *cname, const char *desc, int is_static, int with_names);

/* Generates the C function of one method into out (and site declarations into decls). */
int emit_method(Program *p, const ClassFile *c, const Method *m, Buf *out, Buf *decls, int *site_counter);

#endif
