/*
 * optable.c - table of the JVM opcodes that translate to one C expression or statement.
 * Source: JVM specification (Java SE 8), chapter 6 (one entry per instruction). Reliability: certain.
 * The other opcodes (loads, stores, stack shuffles, invokes, fields, switches...) are handled by code
 * in flow.c and emit_*.c; here they only have a name.
 */
#include "optable.h"

#define T OPF_TABLE
#define B (OPF_TABLE | OPF_BRANCH)
#define ALOAD(n, k, t) {n, "AI", k, T | OPF_ACHK, "RT_ADATA(%0, " t ")[%1]"}
#define ASTORE(n, k, e) {n, "AI" k, 0, T | OPF_ACHK, "RT_ADATA(%0, " e "; "}

const OpInfo op_info[256] = {
	[0x00] = {"nop", "", 0, 0, 0},
	[0x01] = {"aconst_null", "", 'A', T, "NULL"},
	[0x02] = {"iconst_m1", "", 'I', T, "-1"},
	[0x03] = {"iconst_0", "", 'I', T, "0"},
	[0x04] = {"iconst_1", "", 'I', T, "1"},
	[0x05] = {"iconst_2", "", 'I', T, "2"},
	[0x06] = {"iconst_3", "", 'I', T, "3"},
	[0x07] = {"iconst_4", "", 'I', T, "4"},
	[0x08] = {"iconst_5", "", 'I', T, "5"},
	[0x09] = {"lconst_0", "", 'J', T, "0"},
	[0x0a] = {"lconst_1", "", 'J', T, "1"},
	[0x0b] = {"fconst_0", "", 'F', T, "0.0f"},
	[0x0c] = {"fconst_1", "", 'F', T, "1.0f"},
	[0x0d] = {"fconst_2", "", 'F', T, "2.0f"},
	[0x0e] = {"dconst_0", "", 'D', T, "0.0"},
	[0x0f] = {"dconst_1", "", 'D', T, "1.0"},
	[0x10] = {"bipush", 0, 0, 0, 0},
	[0x11] = {"sipush", 0, 0, 0, 0},
	[0x12] = {"ldc", 0, 0, 0, 0},
	[0x13] = {"ldc_w", 0, 0, 0, 0},
	[0x14] = {"ldc2_w", 0, 0, 0, 0},
	[0x15] = {"iload", 0, 0, 0, 0}, [0x16] = {"lload", 0, 0, 0, 0}, [0x17] = {"fload", 0, 0, 0, 0},
	[0x18] = {"dload", 0, 0, 0, 0}, [0x19] = {"aload", 0, 0, 0, 0},
	[0x1a] = {"iload_0", 0, 0, 0, 0}, [0x1b] = {"iload_1", 0, 0, 0, 0}, [0x1c] = {"iload_2", 0, 0, 0, 0}, [0x1d] = {"iload_3", 0, 0, 0, 0},
	[0x1e] = {"lload_0", 0, 0, 0, 0}, [0x1f] = {"lload_1", 0, 0, 0, 0}, [0x20] = {"lload_2", 0, 0, 0, 0}, [0x21] = {"lload_3", 0, 0, 0, 0},
	[0x22] = {"fload_0", 0, 0, 0, 0}, [0x23] = {"fload_1", 0, 0, 0, 0}, [0x24] = {"fload_2", 0, 0, 0, 0}, [0x25] = {"fload_3", 0, 0, 0, 0},
	[0x26] = {"dload_0", 0, 0, 0, 0}, [0x27] = {"dload_1", 0, 0, 0, 0}, [0x28] = {"dload_2", 0, 0, 0, 0}, [0x29] = {"dload_3", 0, 0, 0, 0},
	[0x2a] = {"aload_0", 0, 0, 0, 0}, [0x2b] = {"aload_1", 0, 0, 0, 0}, [0x2c] = {"aload_2", 0, 0, 0, 0}, [0x2d] = {"aload_3", 0, 0, 0, 0},
	[0x3b] = {"istore_0", 0, 0, 0, 0}, [0x3c] = {"istore_1", 0, 0, 0, 0}, [0x3d] = {"istore_2", 0, 0, 0, 0}, [0x3e] = {"istore_3", 0, 0, 0, 0},
	[0x3f] = {"lstore_0", 0, 0, 0, 0}, [0x40] = {"lstore_1", 0, 0, 0, 0}, [0x41] = {"lstore_2", 0, 0, 0, 0}, [0x42] = {"lstore_3", 0, 0, 0, 0},
	[0x43] = {"fstore_0", 0, 0, 0, 0}, [0x44] = {"fstore_1", 0, 0, 0, 0}, [0x45] = {"fstore_2", 0, 0, 0, 0}, [0x46] = {"fstore_3", 0, 0, 0, 0},
	[0x47] = {"dstore_0", 0, 0, 0, 0}, [0x48] = {"dstore_1", 0, 0, 0, 0}, [0x49] = {"dstore_2", 0, 0, 0, 0}, [0x4a] = {"dstore_3", 0, 0, 0, 0},
	[0x4b] = {"astore_0", 0, 0, 0, 0}, [0x4c] = {"astore_1", 0, 0, 0, 0}, [0x4d] = {"astore_2", 0, 0, 0, 0}, [0x4e] = {"astore_3", 0, 0, 0, 0},
	[0x2e] = ALOAD("iaload", 'I', "jint"),
	[0x2f] = ALOAD("laload", 'J', "jlong"),
	[0x30] = ALOAD("faload", 'F', "jfloat"),
	[0x31] = ALOAD("daload", 'D', "jdouble"),
	[0x32] = ALOAD("aaload", 'A', "jref"),
	[0x33] = ALOAD("baload", 'I', "int8_t"),
	[0x34] = ALOAD("caload", 'I', "jchar"),
	[0x35] = ALOAD("saload", 'I', "int16_t"),
	[0x36] = {"istore", 0, 0, 0, 0}, [0x37] = {"lstore", 0, 0, 0, 0}, [0x38] = {"fstore", 0, 0, 0, 0},
	[0x39] = {"dstore", 0, 0, 0, 0}, [0x3a] = {"astore", 0, 0, 0, 0},
	[0x4f] = ASTORE("iastore", "I", "jint)[%1] = %2"),
	[0x50] = ASTORE("lastore", "J", "jlong)[%1] = %2"),
	[0x51] = ASTORE("fastore", "F", "jfloat)[%1] = %2"),
	[0x52] = ASTORE("dastore", "D", "jdouble)[%1] = %2"),
	[0x53] = {"aastore", "AIA", 0, T | OPF_ASCHK, "RT_ADATA(%0, jref)[%1] = %2; "},
	[0x54] = ASTORE("bastore", "I", "int8_t)[%1] = (int8_t)rt_i2b(%2)"),
	[0x55] = ASTORE("castore", "I", "jchar)[%1] = (jchar)rt_i2c(%2)"),
	[0x56] = ASTORE("sastore", "I", "int16_t)[%1] = (int16_t)rt_i2s(%2)"),
	[0x57] = {"pop", 0, 0, 0, 0}, [0x58] = {"pop2", 0, 0, 0, 0}, [0x59] = {"dup", 0, 0, 0, 0},
	[0x5a] = {"dup_x1", 0, 0, 0, 0}, [0x5b] = {"dup_x2", 0, 0, 0, 0}, [0x5c] = {"dup2", 0, 0, 0, 0},
	[0x5d] = {"dup2_x1", 0, 0, 0, 0}, [0x5e] = {"dup2_x2", 0, 0, 0, 0}, [0x5f] = {"swap", 0, 0, 0, 0},
	[0x60] = {"iadd", "II", 'I', T, "rt_iadd(%0, %1)"},
	[0x61] = {"ladd", "JJ", 'J', T, "rt_ladd(%0, %1)"},
	[0x62] = {"fadd", "FF", 'F', T, "%0 + %1"},
	[0x63] = {"dadd", "DD", 'D', T, "%0 + %1"},
	[0x64] = {"isub", "II", 'I', T, "rt_isub(%0, %1)"},
	[0x65] = {"lsub", "JJ", 'J', T, "rt_lsub(%0, %1)"},
	[0x66] = {"fsub", "FF", 'F', T, "%0 - %1"},
	[0x67] = {"dsub", "DD", 'D', T, "%0 - %1"},
	[0x68] = {"imul", "II", 'I', T, "rt_imul(%0, %1)"},
	[0x69] = {"lmul", "JJ", 'J', T, "rt_lmul(%0, %1)"},
	[0x6a] = {"fmul", "FF", 'F', T, "%0 * %1"},
	[0x6b] = {"dmul", "DD", 'D', T, "%0 * %1"},
	[0x6c] = {"idiv", "II", 'I', T | OPF_DIV0, "rt_idiv(%0, %1)"},
	[0x6d] = {"ldiv", "JJ", 'J', T | OPF_DIV0, "rt_ldiv(%0, %1)"},
	[0x6e] = {"fdiv", "FF", 'F', T, "%0 / %1"},
	[0x6f] = {"ddiv", "DD", 'D', T, "%0 / %1"},
	[0x70] = {"irem", "II", 'I', T | OPF_DIV0, "rt_irem(%0, %1)"},
	[0x71] = {"lrem", "JJ", 'J', T | OPF_DIV0, "rt_lrem(%0, %1)"},
	[0x72] = {"frem", "FF", 'F', T, "rt_frem(%0, %1)"},
	[0x73] = {"drem", "DD", 'D', T, "rt_drem(%0, %1)"},
	[0x74] = {"ineg", "I", 'I', T, "rt_ineg(%0)"},
	[0x75] = {"lneg", "J", 'J', T, "rt_lneg(%0)"},
	[0x76] = {"fneg", "F", 'F', T, "-%0"},
	[0x77] = {"dneg", "D", 'D', T, "-%0"},
	[0x78] = {"ishl", "II", 'I', T, "rt_ishl(%0, %1)"},
	[0x79] = {"lshl", "JI", 'J', T, "rt_lshl(%0, %1)"},
	[0x7a] = {"ishr", "II", 'I', T, "rt_ishr(%0, %1)"},
	[0x7b] = {"lshr", "JI", 'J', T, "rt_lshr(%0, %1)"},
	[0x7c] = {"iushr", "II", 'I', T, "rt_iushr(%0, %1)"},
	[0x7d] = {"lushr", "JI", 'J', T, "rt_lushr(%0, %1)"},
	[0x7e] = {"iand", "II", 'I', T, "%0 & %1"},
	[0x7f] = {"land", "JJ", 'J', T, "%0 & %1"},
	[0x80] = {"ior", "II", 'I', T, "%0 | %1"},
	[0x81] = {"lor", "JJ", 'J', T, "%0 | %1"},
	[0x82] = {"ixor", "II", 'I', T, "%0 ^ %1"},
	[0x83] = {"lxor", "JJ", 'J', T, "%0 ^ %1"},
	[0x84] = {"iinc", 0, 0, 0, 0},
	[0x85] = {"i2l", "I", 'J', T, "(jlong)%0"},
	[0x86] = {"i2f", "I", 'F', T, "(jfloat)%0"},
	[0x87] = {"i2d", "I", 'D', T, "(jdouble)%0"},
	[0x88] = {"l2i", "J", 'I', T, "rt_l2i(%0)"},
	[0x89] = {"l2f", "J", 'F', T, "(jfloat)%0"},
	[0x8a] = {"l2d", "J", 'D', T, "(jdouble)%0"},
	[0x8b] = {"f2i", "F", 'I', T, "rt_f2i(%0)"},
	[0x8c] = {"f2l", "F", 'J', T, "rt_f2l(%0)"},
	[0x8d] = {"f2d", "F", 'D', T, "(jdouble)%0"},
	[0x8e] = {"d2i", "D", 'I', T, "rt_d2i(%0)"},
	[0x8f] = {"d2l", "D", 'J', T, "rt_d2l(%0)"},
	[0x90] = {"d2f", "D", 'F', T, "(jfloat)%0"},
	[0x91] = {"i2b", "I", 'I', T, "rt_i2b(%0)"},
	[0x92] = {"i2c", "I", 'I', T, "rt_i2c(%0)"},
	[0x93] = {"i2s", "I", 'I', T, "rt_i2s(%0)"},
	[0x94] = {"lcmp", "JJ", 'I', T, "rt_lcmp(%0, %1)"},
	[0x95] = {"fcmpl", "FF", 'I', T, "rt_fcmp(%0, %1, -1)"},
	[0x96] = {"fcmpg", "FF", 'I', T, "rt_fcmp(%0, %1, 1)"},
	[0x97] = {"dcmpl", "DD", 'I', T, "rt_fcmp(%0, %1, -1)"},
	[0x98] = {"dcmpg", "DD", 'I', T, "rt_fcmp(%0, %1, 1)"},
	[0x99] = {"ifeq", "I", 0, B, "%0 == 0"},
	[0x9a] = {"ifne", "I", 0, B, "%0 != 0"},
	[0x9b] = {"iflt", "I", 0, B, "%0 < 0"},
	[0x9c] = {"ifge", "I", 0, B, "%0 >= 0"},
	[0x9d] = {"ifgt", "I", 0, B, "%0 > 0"},
	[0x9e] = {"ifle", "I", 0, B, "%0 <= 0"},
	[0x9f] = {"if_icmpeq", "II", 0, B, "%0 == %1"},
	[0xa0] = {"if_icmpne", "II", 0, B, "%0 != %1"},
	[0xa1] = {"if_icmplt", "II", 0, B, "%0 < %1"},
	[0xa2] = {"if_icmpge", "II", 0, B, "%0 >= %1"},
	[0xa3] = {"if_icmpgt", "II", 0, B, "%0 > %1"},
	[0xa4] = {"if_icmple", "II", 0, B, "%0 <= %1"},
	[0xa5] = {"if_acmpeq", "AA", 0, B, "%0 == %1"},
	[0xa6] = {"if_acmpne", "AA", 0, B, "%0 != %1"},
	[0xa7] = {"goto", 0, 0, 0, 0}, [0xa8] = {"jsr", 0, 0, 0, 0}, [0xa9] = {"ret", 0, 0, 0, 0},
	[0xaa] = {"tableswitch", 0, 0, 0, 0}, [0xab] = {"lookupswitch", 0, 0, 0, 0},
	[0xac] = {"ireturn", 0, 0, 0, 0}, [0xad] = {"lreturn", 0, 0, 0, 0}, [0xae] = {"freturn", 0, 0, 0, 0},
	[0xaf] = {"dreturn", 0, 0, 0, 0}, [0xb0] = {"areturn", 0, 0, 0, 0}, [0xb1] = {"return", 0, 0, 0, 0},
	[0xb2] = {"getstatic", 0, 0, 0, 0}, [0xb3] = {"putstatic", 0, 0, 0, 0},
	[0xb4] = {"getfield", 0, 0, 0, 0}, [0xb5] = {"putfield", 0, 0, 0, 0},
	[0xb6] = {"invokevirtual", 0, 0, 0, 0}, [0xb7] = {"invokespecial", 0, 0, 0, 0},
	[0xb8] = {"invokestatic", 0, 0, 0, 0}, [0xb9] = {"invokeinterface", 0, 0, 0, 0},
	[0xbb] = {"new", 0, 0, 0, 0}, [0xbc] = {"newarray", 0, 0, 0, 0}, [0xbd] = {"anewarray", 0, 0, 0, 0},
	[0xbe] = {"arraylength", "A", 'I', T | OPF_NCHK, "RT_ALEN(%0)"},
	[0xbf] = {"athrow", 0, 0, 0, 0}, [0xc0] = {"checkcast", 0, 0, 0, 0}, [0xc1] = {"instanceof", 0, 0, 0, 0},
	[0xc2] = {"monitorenter", 0, 0, 0, 0}, [0xc3] = {"monitorexit", 0, 0, 0, 0},
	[0xc4] = {"wide", 0, 0, 0, 0}, [0xc5] = {"multianewarray", 0, 0, 0, 0},
	[0xc6] = {"ifnull", "A", 0, B, "%0 == NULL"},
	[0xc7] = {"ifnonnull", "A", 0, B, "%0 != NULL"},
	[0xc8] = {"goto_w", 0, 0, 0, 0},
};

int32_t op_s4(const uint8_t *p)
{
	return (int32_t)((uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]);
}

int op_s2(const uint8_t *p)
{
	return (int16_t)(p[0] << 8 | p[1]);
}

int op_u2(const uint8_t *p)
{
	return p[0] << 8 | p[1];
}

static int switch_length(const uint8_t *code, uint32_t pc)
{
	uint32_t p = (pc + 4) & ~3u;
	if (code[pc] == OP_TABLESWITCH) {
		int32_t lo = op_s4(code + p + 4), hi = op_s4(code + p + 8);
		return (int)(p - pc) + 12 + 4 * (hi - lo + 1);
	}
	return (int)(p - pc) + 8 + 8 * op_s4(code + p + 4);
}

int op_length(const uint8_t *code, uint32_t pc)
{
	uint8_t op = code[pc];
	if (op == OP_TABLESWITCH || op == OP_LOOKUPSWITCH)
		return switch_length(code, pc);
	if (op == OP_WIDE)
		return code[pc + 1] == OP_IINC ? 6 : 4;
	if ((op >= 0x15 && op <= 0x19) || (op >= 0x36 && op <= 0x3a) || op == OP_BIPUSH || op == OP_LDC || op == OP_NEWARRAY || op == OP_RET)
		return 2;
	if (op == OP_SIPUSH || op == OP_LDC_W || op == OP_LDC2_W || op == OP_IINC || (op >= 0x99 && op <= 0xa8) || (op >= 0xb2 && op <= 0xb8))
		return 3;
	if (op == OP_NEW || op == OP_ANEWARRAY || op == OP_CHECKCAST || op == OP_INSTANCEOF || op == 0xc6 || op == 0xc7)
		return 3;
	if (op == OP_MULTIANEWARRAY)
		return 4;
	if (op == OP_INVOKEINTERFACE || op == OP_INVOKEDYNAMIC || op == OP_GOTO_W || op == OP_JSR_W)
		return 5;
	return op_info[op].name ? 1 : 0;
}
