/*
 * util.h - helpers of the translator: growable text buffer, formatted strings, C name mangling,
 * method descriptors. Mangling rules are described in docs/ENGINE.md. Reliability: certain (own design).
 */
#ifndef J2C_UTIL_H
#define J2C_UTIL_H

#include <stdarg.h>
#include <stddef.h>

typedef struct {
	char *s;
	size_t len, cap;
} Buf;

void buf_put(Buf *b, const char *s);
void buf_printf(Buf *b, const char *fmt, ...);
void buf_free(Buf *b);

char *xstrdup(const char *s);
char *fmt(const char *f, ...);
char *vfmt(const char *f, va_list ap);
/* Allocation that never returns NULL: out of memory ends j2c with a message. */
void *xcalloc(size_t n, size_t size);
void *xrealloc(void *p, size_t size);

/* Java internal name / member name -> C identifier part ('/' -> '_', '_' -> '_1', ';' -> '_2', '[' -> '_3',
 * '$' -> '_4', other characters -> '_0xxxx'); "<init>" -> "_init", "<clinit>" -> "_clinit". */
char *mangle(const char *javaname);
/* A class of the JAR in a package of a platform API (vendor APIs: com/nokia/mid/...): its C names get the prefix
 * j2c_jar_, so the copy of the JAR and the class of the engine with the same Java name can both exist. */
void mangle_jar_own(const char *javaname);
/* C name of a method: <Class>_<name>__<argument descriptors>. */
char *mangle_method(const char *cls, const char *name, const char *desc);

/* Type letter of a descriptor ('I' for Z, B, C, S and I; 'A' for references; 'J', 'F', 'D', 'V'). */
char desc_kind(const char *desc);
/* Parses the arguments of a method descriptor: kinds[] gets one letter per argument (as desc_kind);
 * returns the count. *ret gets the kind of the return type. */
int desc_args(const char *desc, char *kinds, int max, char *ret);
/* Number of local variable words taken by the arguments (long and double take 2). */
int desc_arg_words(const char *desc);
/* C type of a kind letter: "jint", "jlong", "jfloat", "jdouble", "jref", "void". */
const char *ctype(char kind);
/* C string literal (with quotes) of a modified UTF-8 string, non-ASCII bytes as octal escapes. */
char *c_string(const char *s);
/* Text safe inside a C comment (no "*" "/" sequence, no control characters), at most max bytes. */
char *comment_text(const char *s, size_t max);

#endif
