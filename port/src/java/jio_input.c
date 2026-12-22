/*
 * jio_input.c - java.io.InputStream (abstract base with read(byte[],int,int) on top of read()),
 * ByteArrayInputStream, and Class.getResourceAsStream (entries of the application JAR).
 * Source: CLDC 1.1 API. Reliability: certain.
 */
#include "jio.h"
#include "rt_ops.h"
#include "../jar/zip.h"

#include <stdlib.h>
#include <string.h>

#define BAIS(o) ((struct java_io_ByteArrayInputStream *)(o))

static Zip app_jar;
static int app_jar_open;

int rt_resource_open(const char *jar_path)
{
	if (zip_open(&app_jar, jar_path) != 0)
		return -1;
	app_jar_open = 1;
	return 0;
}

int rt_resource_count(void)
{
	return app_jar_open ? app_jar.count : 0;
}

const char *rt_resource_name(int i)
{
	return app_jar_open && i >= 0 && i < app_jar.count ? app_jar.entries[i].name : NULL;
}

uint8_t *rt_resource_bytes(const char *name, size_t *size)
{
	if (!app_jar_open)
		return NULL;
	while (*name == '/')
		name++;
	int i = zip_find(&app_jar, name);
	return i < 0 ? NULL : zip_extract(&app_jar, i, size);
}

jref java_lang_Class_getResourceAsStream__Ljava_lang_String_2(jref self, jref name)
{
	(void)self;
	if (rt_nchk(name))
		return NULL;
	char *n = rt_string_to_utf8(name);
	size_t size = 0;
	uint8_t *data = rt_resource_bytes(n, &size);
	free(n);
	if (!data)
		return NULL;
	jref s = jio_bais_new(data, size);
	free(data);
	return s;
}

/* ---------------------------------------------------------------- ByteArrayInputStream */

void java_io_ByteArrayInputStream__init___3BII(jref self, jref buf, jint off, jint n)
{
	if (rt_nchk(buf))
		return;
	BAIS(self)->buf = buf;
	BAIS(self)->pos = BAIS(self)->mark = off;
	BAIS(self)->count = off + n < RT_ALEN(buf) ? off + n : RT_ALEN(buf);
}

void java_io_ByteArrayInputStream__init___3B(jref self, jref buf)
{
	if (!rt_nchk(buf))
		java_io_ByteArrayInputStream__init___3BII(self, buf, 0, RT_ALEN(buf));
}

jref jio_bais_new(const uint8_t *data, size_t n)
{
	RT_NATIVE_FRAME(F, r, 1, "jio_bais_new");
	r[0] = rt_new_array(rt_array_of(&rt_prim_B), (jint)n);
	memcpy(RT_ADATA(r[0], uint8_t), data, n);
	jref s = rt_new(&java_io_ByteArrayInputStream__class);
	java_io_ByteArrayInputStream__init___3B(s, r[0]);
	rt_leave(&F);
	return s;
}

jint java_io_ByteArrayInputStream_read__(jref self)
{
	struct java_io_ByteArrayInputStream *b = BAIS(self);
	return b->pos < b->count ? RT_ADATA(b->buf, uint8_t)[b->pos++] : -1;
}

static int range_bad(jref arr, jint off, jint n)
{
	if (rt_nchk(arr))
		return 1;
	if (off < 0 || n < 0 || off > RT_ALEN(arr) - n) {
		rt_throw_new(&java_lang_IndexOutOfBoundsException__class, NULL);
		return 1;
	}
	return 0;
}

jint java_io_ByteArrayInputStream_read___3BII(jref self, jref arr, jint off, jint n)
{
	struct java_io_ByteArrayInputStream *b = BAIS(self);
	if (range_bad(arr, off, n))
		return 0;
	if (b->pos >= b->count)
		return -1; /* also for n == 0, as in Java */
	if (n > b->count - b->pos)
		n = b->count - b->pos;
	memcpy(RT_ADATA(arr, uint8_t) + off, RT_ADATA(b->buf, uint8_t) + b->pos, (size_t)n);
	b->pos += n;
	return n;
}

jint java_io_ByteArrayInputStream_available__(jref self) { return BAIS(self)->count - BAIS(self)->pos; }
void java_io_ByteArrayInputStream_reset__(jref self) { BAIS(self)->pos = BAIS(self)->mark; }
void java_io_ByteArrayInputStream_mark__I(jref self, jint limit) { (void)limit; BAIS(self)->mark = BAIS(self)->pos; }

jlong java_io_ByteArrayInputStream_skip__J(jref self, jlong n)
{
	jlong left = BAIS(self)->count - BAIS(self)->pos;
	if (n > left)
		n = left;
	if (n < 0)
		n = 0;
	BAIS(self)->pos += (jint)n;
	return n;
}

/* ---------------------------------------------------------------- InputStream (generic, on read()) */

jint jio_read_byte(jref in)
{
	if (in->cls == &java_io_ByteArrayInputStream__class)
		return java_io_ByteArrayInputStream_read__(in);
	RtFn fn = rt_find_method(in->cls, "read", "()I");
	return ((jint(*)(jref))fn)(in);
}


jint java_io_InputStream_read___3BII(jref self, jref arr, jint off, jint n)
{
	if (range_bad(arr, off, n))
		return 0;
	jint i = 0;
	for (; i < n; i++) {
		jint b = jio_read_byte(self);
		if (rt_exc || b < 0)
			break;
		RT_ADATA(arr, int8_t)[off + i] = (int8_t)rt_i2b(b);
	}
	return (i == 0 && n > 0) ? -1 : i;
}

jint java_io_InputStream_read___3B(jref self, jref arr)
{
	if (rt_nchk(arr))
		return 0;
	RtFn fn = rt_find_method(self->cls, "read", "([BII)I");
	return ((jint(*)(jref, jref, jint, jint))fn)(self, arr, 0, RT_ALEN(arr));
}

jlong java_io_InputStream_skip__J(jref self, jlong n)
{
	jlong i = 0;
	while (i < n && jio_read_byte(self) >= 0 && !rt_exc)
		i++;
	return i;
}

jint java_io_InputStream_available__(jref self) { (void)self; return 0; }
void java_io_InputStream_close__(jref self) { (void)self; }

uint8_t *jio_read_all(jref in, size_t *size)
{
	size_t n = 0, cap = 4096;
	uint8_t *buf = malloc(cap);
	for (jint b; buf && (b = jio_read_byte(in)) >= 0 && !rt_exc;) {
		if (n == cap) {
			uint8_t *grown = realloc(buf, cap *= 2);
			if (!grown)
				free(buf); /* NULL below: the caller treats it as unreadable */
			buf = grown;
		}
		if (buf)
			buf[n++] = (uint8_t)b;
	}
	*size = n;
	return buf;
}

/* CLDC: the default stream has no mark. */
static void no_mark(jref self, jint limit) { (void)self, (void)limit; }
static void no_reset(jref self) { (void)self, rt_throw_new(&java_io_IOException__class, "mark not supported"); }

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod is_methods[] = {
	M("read", "([BII)I", java_io_InputStream_read___3BII),
	M("read", "([B)I", java_io_InputStream_read___3B),
	M("skip", "(J)J", java_io_InputStream_skip__J),
	M("available", "()I", java_io_InputStream_available__),
	M("close", "()V", java_io_InputStream_close__),
	M("mark", "(I)V", no_mark), M("reset", "()V", no_reset),
};

RtClass java_io_InputStream__class = {
	.name = "java/io/InputStream", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct java_lang_Object), .methods = is_methods, .nmethods = sizeof(is_methods) / sizeof(is_methods[0]),
	.init_state = RT_INIT_DONE,
};

static const RtMethod bais_methods[] = {
	M("read", "()I", java_io_ByteArrayInputStream_read__),
	M("read", "([BII)I", java_io_ByteArrayInputStream_read___3BII),
	M("available", "()I", java_io_ByteArrayInputStream_available__),
	M("skip", "(J)J", java_io_ByteArrayInputStream_skip__J),
	M("reset", "()V", java_io_ByteArrayInputStream_reset__),
	M("mark", "(I)V", java_io_ByteArrayInputStream_mark__I),
};
static const uint16_t bais_refs[] = {offsetof(struct java_io_ByteArrayInputStream, buf)};

RtClass java_io_ByteArrayInputStream__class = {
	.name = "java/io/ByteArrayInputStream", .super = &java_io_InputStream__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_io_ByteArrayInputStream), .refs = bais_refs, .nrefs = 1,
	.methods = bais_methods, .nmethods = sizeof(bais_methods) / sizeof(bais_methods[0]), .init_state = RT_INIT_DONE,
};
