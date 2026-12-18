/*
 * optable.h - JVM opcodes: names, lengths, and the stack effect and C template of the "simple" opcodes
 * (constants, arithmetic, conversions, comparisons, array loads and stores, conditional branches).
 * Source: JVM specification (Java SE 8), chapter 6. Reliability: certain.
 */
#ifndef J2C_OPTABLE_H
#define J2C_OPTABLE_H

#include <stdint.h>

enum {
	OPF_TABLE = 1,   /* fully described by pops/push/tmpl */
	OPF_ACHK = 2,    /* array null and bounds check on %0, %1 */
	OPF_ASCHK = 4,   /* aastore check (%0, %1, %2) */
	OPF_DIV0 = 8,    /* divide-by-zero check on %1 */
	OPF_NCHK = 16,   /* null check on %0 */
	OPF_BRANCH = 32  /* conditional branch: tmpl is the condition, 2-byte offset */
};

typedef struct {
	const char *name;
	const char *pops; /* kinds of the popped values, deepest first: I J F D A */
	char push;        /* kind of the pushed value, 0 for none */
	uint8_t flags;
	const char *tmpl; /* C expression (or statement when push is 0) with %0 %1 %2 */
} OpInfo;

extern const OpInfo op_info[256];

/* Length in bytes of the instruction at pc (tableswitch / lookupswitch padding, wide); 0 if unknown. */
int op_length(const uint8_t *code, uint32_t pc);

/* Big-endian operands. */
int32_t op_s4(const uint8_t *p);
int op_s2(const uint8_t *p);
int op_u2(const uint8_t *p);

enum {
	OP_NOP = 0x00, OP_BIPUSH = 0x10, OP_SIPUSH = 0x11, OP_LDC = 0x12, OP_LDC_W = 0x13, OP_LDC2_W = 0x14,
	OP_ILOAD = 0x15, OP_ALOAD = 0x19, OP_ILOAD_0 = 0x1a, OP_ALOAD_3 = 0x2d, OP_ISTORE = 0x36, OP_ASTORE = 0x3a,
	OP_ISTORE_0 = 0x3b, OP_ASTORE_3 = 0x4e, OP_POP = 0x57, OP_POP2 = 0x58, OP_DUP = 0x59, OP_DUP_X1 = 0x5a,
	OP_DUP_X2 = 0x5b, OP_DUP2 = 0x5c, OP_DUP2_X1 = 0x5d, OP_DUP2_X2 = 0x5e, OP_SWAP = 0x5f, OP_IINC = 0x84,
	OP_GOTO = 0xa7, OP_JSR = 0xa8, OP_RET = 0xa9, OP_TABLESWITCH = 0xaa, OP_LOOKUPSWITCH = 0xab,
	OP_IRETURN = 0xac, OP_RETURN = 0xb1, OP_GETSTATIC = 0xb2, OP_PUTSTATIC = 0xb3, OP_GETFIELD = 0xb4,
	OP_PUTFIELD = 0xb5, OP_INVOKEVIRTUAL = 0xb6, OP_INVOKESPECIAL = 0xb7, OP_INVOKESTATIC = 0xb8,
	OP_INVOKEINTERFACE = 0xb9, OP_INVOKEDYNAMIC = 0xba, OP_NEW = 0xbb, OP_NEWARRAY = 0xbc, OP_ANEWARRAY = 0xbd,
	OP_ATHROW = 0xbf, OP_CHECKCAST = 0xc0, OP_INSTANCEOF = 0xc1, OP_MONITORENTER = 0xc2, OP_MONITOREXIT = 0xc3,
	OP_WIDE = 0xc4, OP_MULTIANEWARRAY = 0xc5, OP_GOTO_W = 0xc8, OP_JSR_W = 0xc9
};

#endif
