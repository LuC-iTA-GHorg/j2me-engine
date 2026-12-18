/*
 * program.h - the set of classes being translated: lookup, resolution of fields and methods along the
 * class hierarchy, external (system) references, string literals. Reliability: certain (own design;
 * resolution rules from the JVM specification, section 5.4.3).
 */
#ifndef J2C_PROGRAM_H
#define J2C_PROGRAM_H

#include "classfile.h"
#include "util.h"

/* A reference to something outside the translated classes (implemented by the runtime). */
enum { EXT_CLASS, EXT_STATIC_METHOD, EXT_SPECIAL_METHOD, EXT_VIRTUAL_METHOD, EXT_STATIC_FIELD, EXT_INSTANCE_FIELD };

typedef struct {
	int kind;
	const char *cls, *name, *desc; /* name and desc are "" for EXT_CLASS */
} ExtRef;

typedef struct {
	ClassFile **classes;
	int nclasses;
	ExtRef *ext;
	int next, capext;
	const char **lits; /* string literals (modified UTF-8), in order of first use */
	int nlits, caplits;
} Program;

ClassFile *prog_find(const Program *p, const char *name);
int prog_is_game(const Program *p, const char *name);

/* Records an external reference (duplicates are ignored). */
void prog_add_ext(Program *p, int kind, const char *cls, const char *name, const char *desc);
/* Index of a string literal in the global table (added on first use). */
int prog_lit(Program *p, const char *utf8);

/* Field resolution: the translated class that declares the field (walking superclasses and
 * superinterfaces of cls), or NULL when the field belongs to a system class. *field gets the field. */
ClassFile *prog_field_owner(const Program *p, const char *cls, const char *name, const char *desc, const Field **field);
/* Method resolution for invokestatic / invokespecial: the translated class that declares the method
 * with code, or NULL when the walk reaches a system class (then *ext_cls gets that class name). */
ClassFile *prog_method_owner(const Program *p, const char *cls, const char *name, const char *desc, const char **ext_cls);
/* First system class at or above cls (cls itself when it is a system class). */
const char *prog_system_base(const Program *p, const char *cls);

/* Is the method declared (with or without code) by cls, its superclasses or its interfaces among the
 * translated classes? */
int prog_declares(const Program *p, const char *cls, const char *name, const char *desc);

/* Sorts the external references (for --list-externals and the generated header). */
void prog_sort_ext(Program *p);

#endif
