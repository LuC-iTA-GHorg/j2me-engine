/*
 * jio_output.c - java.io.OutputStream, ByteArrayOutputStream, DataOutputStream and PrintStream (System.out,
 * System.err). Source: CLDC 1.1 API. Reliability: certain. PrintStream writes UTF-8 to the console.
 */
#include "jio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BAOS(o) ((struct java_io_ByteArrayOutputStream *)(o))
#define DOS(o) ((struct java_io_DataOutputStream *)(o))
#define PS(o) ((struct java_io_PrintStream *)(o))

/* ---------------------------------------------------------------- ByteArrayOutputStream */

void java_io_ByteArrayOutputStream__init__I(jref self, jint cap)
{
	BAOS(self)->buf = rt_new_array(rt_array_of(&rt_prim_B), cap > 0 ? cap : 32);
}

void java_io_ByteArrayOutputStream__init__(jref self) { java_io_ByteArrayOutputStream__init__I(self, 32); }

static int baos_room(jref self, jint extra)
{
	jint need = BAOS(self)->count + extra, cap = RT_ALEN(BAOS(self)->buf);
	if (need <= cap)
		return 0;
	jref arr = rt_new_array(BAOS(self)->buf->cls, cap * 2 > need ? cap * 2 : need);
	if (!arr)
		return 1;
	memcpy(RT_ADATA(arr, uint8_t), RT_ADATA(BAOS(self)->buf, uint8_t), (size_t)BAOS(self)->count);
	BAOS(self)->buf = arr;
	return 0;
}

void java_io_ByteArrayOutputStream_write__I(jref self, jint b)
{
	if (!baos_room(self, 1))
		RT_ADATA(BAOS(self)->buf, uint8_t)[BAOS(self)->count++] = (uint8_t)(b & 0xFF);
}

void java_io_ByteArrayOutputStream_write___3BII(jref self, jref arr, jint off, jint n)
{
	if (rt_nchk(arr))
		return;
	if (off < 0 || n < 0 || off > RT_ALEN(arr) - n) {
		rt_throw_new(&java_lang_IndexOutOfBoundsException__class, NULL);
		return;
	}
	if (!baos_room(self, n)) {
		memcpy(RT_ADATA(BAOS(self)->buf, uint8_t) + BAOS(self)->count, RT_ADATA(arr, uint8_t) + off, (size_t)n);
		BAOS(self)->count += n;
	}
}

jref java_io_ByteArrayOutputStream_toByteArray__(jref self)
{
	jref a = rt_new_array(BAOS(self)->buf->cls, BAOS(self)->count);
	memcpy(RT_ADATA(a, uint8_t), RT_ADATA(BAOS(self)->buf, uint8_t), (size_t)BAOS(self)->count);
	return a;
}

jint java_io_ByteArrayOutputStream_size__(jref self) { return BAOS(self)->count; }
void java_io_ByteArrayOutputStream_reset__(jref self) { BAOS(self)->count = 0; }
void java_io_OutputStream_close__(jref self) { (void)self; }
void java_io_OutputStream_flush__(jref self) { (void)self; }

/* out.write(b) through virtual dispatch (fast path for ByteArrayOutputStream). */
static void jio_write_byte(jref out, jint b)
{
	if (out->cls == &java_io_ByteArrayOutputStream__class)
		java_io_ByteArrayOutputStream_write__I(out, b);
	else
		((void (*)(jref, jint))rt_find_method(out->cls, "write", "(I)V"))(out, b);
}

void java_io_OutputStream_write___3BII(jref self, jref arr, jint off, jint n)
{
	if (rt_nchk(arr))
		return;
	if (off < 0 || n < 0 || off > RT_ALEN(arr) - n) {
		rt_throw_new(&java_lang_IndexOutOfBoundsException__class, NULL);
		return;
	}
	for (jint i = 0; i < n && !rt_exc; i++)
		jio_write_byte(self, RT_ADATA(arr, uint8_t)[off + i]);
}

void java_io_OutputStream_write___3B(jref self, jref arr)
{
	if (!rt_nchk(arr))
		((void (*)(jref, jref, jint, jint))rt_find_method(self->cls, "write", "([BII)V"))(self, arr, 0, RT_ALEN(arr));
}

/* ---------------------------------------------------------------- DataOutputStream */

void java_io_DataOutputStream__init__Ljava_io_OutputStream_2(jref self, jref out) { DOS(self)->out = out; }

static void put_n(jref self, uint64_t v, int n)
{
	if (rt_nchk(DOS(self)->out))
		return;
	for (int i = n - 1; i >= 0 && !rt_exc; i--)
		jio_write_byte(DOS(self)->out, (jint)((v >> (8 * i)) & 0xFF));
	DOS(self)->written += n;
}

void java_io_DataOutputStream_write__I(jref self, jint b) { put_n(self, (uint32_t)b, 1); }
void java_io_DataOutputStream_writeBoolean__Z(jref self, jint b) { put_n(self, b ? 1 : 0, 1); }
void java_io_DataOutputStream_writeByte__I(jref self, jint b) { put_n(self, (uint32_t)b, 1); }
void java_io_DataOutputStream_writeShort__I(jref self, jint v) { put_n(self, (uint32_t)v, 2); }
void java_io_DataOutputStream_writeChar__I(jref self, jint v) { put_n(self, (uint32_t)v, 2); }
void java_io_DataOutputStream_writeInt__I(jref self, jint v) { put_n(self, (uint32_t)v, 4); }
void java_io_DataOutputStream_writeLong__J(jref self, jlong v) { put_n(self, (uint64_t)v, 8); }

void java_io_DataOutputStream_writeUTF__Ljava_lang_String_2(jref self, jref s)
{
	if (rt_nchk(s))
		return;
	const jchar *c = RT_STR_CHARS(s);
	jint n = RT_STR_LEN(s), len = 0;
	for (jint i = 0; i < n; i++)
		len += (c[i] >= 1 && c[i] < 0x80) ? 1 : c[i] < 0x800 ? 2 : 3;
	if (len > 65535) {
		rt_throw_new(&java_io_IOException__class, "UTF string too long");
		return;
	}
	put_n(self, (uint32_t)len, 2);
	for (jint i = 0; i < n && !rt_exc; i++) {
		uint32_t u = c[i];
		if (u >= 1 && u < 0x80)
			put_n(self, u, 1);
		else if (u < 0x800)
			put_n(self, ((0xC0 | (u >> 6)) << 8) | (0x80 | (u & 0x3F)), 2);
		else
			put_n(self, ((0xE0 | (u >> 12)) << 16) | ((0x80 | ((u >> 6) & 0x3F)) << 8) | (0x80 | (u & 0x3F)), 3);
	}
}

void java_io_DataOutputStream_close__(jref self)
{
	jref out = DOS(self)->out;
	if (out)
		((void (*)(jref))rt_find_method(out->cls, "close", "()V"))(out);
}

void java_io_DataOutputStream_flush__(jref self) { (void)self; }

/* ---------------------------------------------------------------- PrintStream */

jref jio_print_stream_new(int to_stderr)
{
	jref p = rt_new(&java_io_PrintStream__class);
	PS(p)->to_stderr = to_stderr;
	return p;
}

static void ps_text(jref self, const char *s, int newline)
{
	rt_print_utf8(PS(self)->to_stderr, s);
	if (newline)
		rt_print_utf8(PS(self)->to_stderr, "\n");
}

static void ps_string(jref self, jref str, int newline)
{
	char *u = rt_string_to_utf8(str);
	ps_text(self, u, newline);
	free(u);
}

void java_io_PrintStream_println__Ljava_lang_String_2(jref self, jref s) { ps_string(self, s, 1); }
void java_io_PrintStream_print__Ljava_lang_String_2(jref self, jref s) { ps_string(self, s, 0); }
void java_io_PrintStream_println__(jref self) { ps_text(self, "", 1); }

void java_io_PrintStream_println__I(jref self, jint v)
{
	char b[16];
	snprintf(b, sizeof(b), "%d", v);
	ps_text(self, b, 1);
}

void java_io_PrintStream_print__I(jref self, jint v)
{
	char b[16];
	snprintf(b, sizeof(b), "%d", v);
	ps_text(self, b, 0);
}

void java_io_PrintStream_println__J(jref self, jlong v)
{
	char b[32];
	snprintf(b, sizeof(b), "%lld", (long long)v);
	ps_text(self, b, 1);
}

void java_io_PrintStream_println__Z(jref self, jint v) { ps_text(self, v ? "true" : "false", 1); }

void java_io_PrintStream_println__C(jref self, jint c)
{
	jchar ch = (jchar)c;
	RT_NATIVE_FRAME(F, r, 1, "PrintStream.println(C)V");
	r[0] = rt_string_from_chars(&ch, 1);
	ps_string(self, r[0], 1);
	rt_leave(&F);
}

void java_io_PrintStream_println__Ljava_lang_Object_2(jref self, jref o)
{
	RT_NATIVE_FRAME(F, r, 1, "PrintStream.println(Object)V");
	r[0] = o ? ((jref(*)(jref))rt_find_method(o->cls, "toString", "()Ljava/lang/String;"))(o) : NULL;
	if (!rt_exc)
		ps_string(self, r[0], 1);
	rt_leave(&F);
}

void java_io_PrintStream_flush__(jref self) { fflush(PS(self)->to_stderr ? stderr : stdout); }

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod os_methods[] = {
	M("write", "([BII)V", java_io_OutputStream_write___3BII),
	M("write", "([B)V", java_io_OutputStream_write___3B),
	M("close", "()V", java_io_OutputStream_close__),
	M("flush", "()V", java_io_OutputStream_flush__),
};
RtClass java_io_OutputStream__class = {
	.name = "java/io/OutputStream", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct java_lang_Object), .methods = os_methods, .nmethods = 4, .init_state = RT_INIT_DONE,
};

static const RtMethod baos_methods[] = {
	M("write", "(I)V", java_io_ByteArrayOutputStream_write__I),
	M("write", "([BII)V", java_io_ByteArrayOutputStream_write___3BII),
	M("toByteArray", "()[B", java_io_ByteArrayOutputStream_toByteArray__),
	M("size", "()I", java_io_ByteArrayOutputStream_size__),
	M("reset", "()V", java_io_ByteArrayOutputStream_reset__),
};
static const uint16_t baos_refs[] = {offsetof(struct java_io_ByteArrayOutputStream, buf)};
RtClass java_io_ByteArrayOutputStream__class = {
	.name = "java/io/ByteArrayOutputStream", .super = &java_io_OutputStream__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_io_ByteArrayOutputStream), .refs = baos_refs, .nrefs = 1,
	.methods = baos_methods, .nmethods = 5, .init_state = RT_INIT_DONE,
};

static const RtMethod dos_methods[] = {
	M("write", "(I)V", java_io_DataOutputStream_write__I),
	M("writeBoolean", "(Z)V", java_io_DataOutputStream_writeBoolean__Z),
	M("writeByte", "(I)V", java_io_DataOutputStream_writeByte__I),
	M("writeShort", "(I)V", java_io_DataOutputStream_writeShort__I),
	M("writeChar", "(I)V", java_io_DataOutputStream_writeChar__I),
	M("writeInt", "(I)V", java_io_DataOutputStream_writeInt__I),
	M("writeLong", "(J)V", java_io_DataOutputStream_writeLong__J),
	M("writeUTF", "(Ljava/lang/String;)V", java_io_DataOutputStream_writeUTF__Ljava_lang_String_2),
	M("close", "()V", java_io_DataOutputStream_close__),
	M("flush", "()V", java_io_DataOutputStream_flush__),
};
static const uint16_t dos_refs[] = {offsetof(struct java_io_DataOutputStream, out)};
RtClass java_io_DataOutputStream__class = {
	.name = "java/io/DataOutputStream", .super = &java_io_OutputStream__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_io_DataOutputStream), .refs = dos_refs, .nrefs = 1,
	.methods = dos_methods, .nmethods = sizeof(dos_methods) / sizeof(dos_methods[0]), .init_state = RT_INIT_DONE,
};

static const RtMethod ps_methods[] = {
	M("println", "(Ljava/lang/String;)V", java_io_PrintStream_println__Ljava_lang_String_2),
	M("print", "(Ljava/lang/String;)V", java_io_PrintStream_print__Ljava_lang_String_2),
	M("println", "()V", java_io_PrintStream_println__),
	M("println", "(I)V", java_io_PrintStream_println__I),
	M("print", "(I)V", java_io_PrintStream_print__I),
	M("println", "(J)V", java_io_PrintStream_println__J),
	M("println", "(Z)V", java_io_PrintStream_println__Z),
	M("println", "(C)V", java_io_PrintStream_println__C),
	M("println", "(Ljava/lang/Object;)V", java_io_PrintStream_println__Ljava_lang_Object_2),
	M("flush", "()V", java_io_PrintStream_flush__),
};
RtClass java_io_PrintStream__class = {
	.name = "java/io/PrintStream", .super = &java_io_OutputStream__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_io_PrintStream), .methods = ps_methods, .nmethods = sizeof(ps_methods) / sizeof(ps_methods[0]),
	.init_state = RT_INIT_DONE,
};
