/*
 * classfile.h - parsed Java class file: constant pool, fields, methods, Code attributes, exception tables.
 * Source: JVM specification (Java SE 8), chapter 4. Reliability: certain.
 */
#ifndef J2C_CLASSFILE_H
#define J2C_CLASSFILE_H

#include <stddef.h>
#include <stdint.h>

enum {
	CP_UTF8 = 1, CP_INTEGER = 3, CP_FLOAT = 4, CP_LONG = 5, CP_DOUBLE = 6, CP_CLASS = 7, CP_STRING = 8,
	CP_FIELDREF = 9, CP_METHODREF = 10, CP_IMETHODREF = 11, CP_NAMETYPE = 12
};

enum {
	ACC_PUBLIC = 0x0001, ACC_PRIVATE = 0x0002, ACC_STATIC = 0x0008, ACC_FINAL = 0x0010, ACC_NATIVE = 0x0100,
	ACC_INTERFACE = 0x0200, ACC_ABSTRACT = 0x0400
};

typedef struct {
	uint8_t tag;
	uint16_t a, b;      /* indices (class, name_and_type, name, descriptor, string) */
	uint32_t bits;      /* integer / float bits */
	uint64_t bits64;    /* long / double bits */
	char *utf8;         /* CP_UTF8: modified UTF-8, NUL-terminated (never has raw NUL bytes) */
	uint16_t utf8_len;
} CpEntry;

typedef struct {
	uint16_t start, end, handler, catch_type; /* catch_type 0 = any */
} ExcEntry;

typedef struct {
	uint16_t flags;
	const char *name, *desc;
	uint16_t max_stack, max_locals;
	uint32_t code_len;
	const uint8_t *code; /* NULL for abstract and native methods */
	ExcEntry *exc;
	int nexc;
} Method;

typedef struct {
	uint16_t flags;
	const char *name, *desc;
	uint16_t const_index; /* ConstantValue attribute, 0 if none */
} Field;

typedef struct ClassFile {
	uint16_t flags;
	const char *name, *super; /* super is NULL for java/lang/Object */
	const char **ifaces;
	int nifaces;
	CpEntry *cp;
	int cp_count;
	Field *fields;
	int nfields;
	Method *methods;
	int nmethods;
	uint8_t *data; /* raw bytes, owned (Code attributes point into it) */
} ClassFile;

/* Parses a class file (takes ownership of data). Returns 0, or -1 with a message on stderr. */
int class_parse(ClassFile *c, uint8_t *data, size_t size, const char *what);

const char *cp_utf8(const ClassFile *c, int i);
const char *cp_class_name(const ClassFile *c, int i);
/* Fieldref / Methodref / InterfaceMethodref: class, name and descriptor. */
void cp_member(const ClassFile *c, int i, const char **cls, const char **name, const char **desc);

#endif
