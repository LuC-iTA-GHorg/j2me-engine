/*
 * flow.h - data-flow analysis of a method: reachable instructions, operand stack depth and the type of
 * every stack word at the start of each instruction, branch targets and exception handlers.
 * Class files of CLDC 1.0 have no StackMapTable, so the types are computed here (JVM spec 4.10.2.2,
 * type inference). Reliability: certain.
 */
#ifndef J2C_FLOW_H
#define J2C_FLOW_H

#include "classfile.h"
#include "program.h"

/* Type of one stack word: 'I' int, 'F' float, 'A' reference, 'J' / 'D' first word of long / double,
 * 'j' / 'd' second word, 'T' unusable (merge of different types). */
typedef struct {
	uint32_t len;     /* code length */
	int16_t *depth;   /* per pc: stack words at entry, -1 when pc is not a reachable instruction */
	char **types;     /* per pc: depth type letters */
	uint8_t *target;  /* per pc: 1 when it needs a label (branch target or handler entry) */
} Flow;

/* Stack effect of an instruction that is not a stack shuffle: popped kinds (deepest first) and pushed kind. */
typedef struct {
	char pops[260];
	char push;
	int shuffle;        /* 1 for pop, pop2, dup*, swap: see flow_shuffle */
} Effect;

int flow_analyze(const ClassFile *c, const Method *m, Flow *f);
void flow_free(Flow *f);

/* Effect of the instruction at pc; returns -1 for an unsupported instruction. */
int flow_effect(const ClassFile *c, const Method *m, uint32_t pc, Effect *e);
/* Stack shuffles: number of words consumed and the pattern of produced words (bottom to top, '1' = top). */
void flow_shuffle(uint8_t op, int *consume, const char **pattern);

#endif
