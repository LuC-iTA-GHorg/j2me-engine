/*
 * jio.h - java.io classes implemented in C: layouts and helpers shared by the stream modules and by
 * other native modules (for example MMAPI reading an InputStream). Reliability: certain (own design).
 */
#ifndef J2ME_JIO_H
#define J2ME_JIO_H

#include "jl.h"

struct java_io_ByteArrayInputStream {
	struct java_lang_Object super;
	jref buf; /* byte[] */
	jint pos, count, mark;
};

struct java_io_DataInputStream {
	struct java_lang_Object super;
	jref in; /* InputStream */
};

struct java_io_ByteArrayOutputStream {
	struct java_lang_Object super;
	jref buf; /* byte[] */
	jint count;
};

struct java_io_DataOutputStream {
	struct java_lang_Object super;
	jref out; /* OutputStream */
	jint written;
};

struct java_io_PrintStream {
	struct java_lang_Object super;
	jint to_stderr;
};

extern RtClass java_io_InputStream__class, java_io_ByteArrayInputStream__class, java_io_DataInputStream__class;
extern RtClass java_io_OutputStream__class, java_io_ByteArrayOutputStream__class, java_io_DataOutputStream__class;
extern RtClass java_io_PrintStream__class;

/* in.read() through virtual dispatch (fast path for ByteArrayInputStream): 0..255, -1 at the end. */
jint jio_read_byte(jref in);
/* out.write(b) through virtual dispatch (fast path for ByteArrayOutputStream). */
void jio_write_byte(jref out, jint b);
/* A ByteArrayInputStream over a copy of data[0..n). */
jref jio_bais_new(const uint8_t *data, size_t n);
/* All remaining bytes of an InputStream (malloc'd), for native readers (PNG, MIDI, M3G). */
uint8_t *jio_read_all(jref in, size_t *size);

/* Resources of the application JAR (opened by rt_main from --jar). NULL when absent. Caller frees. */
uint8_t *rt_resource_bytes(const char *name, size_t *size);
int rt_resource_open(const char *jar_path);
int rt_resource_count(void);            /* entries of the application JAR (0 without --jar) */
const char *rt_resource_name(int i);    /* name of entry i, in the order of the JAR directory */

#endif
