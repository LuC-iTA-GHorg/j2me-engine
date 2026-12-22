/*
 * jio_data_in.c - java.io.DataInputStream: big-endian primitives and modified UTF-8 strings read from
 * another InputStream (virtual read()). Source: CLDC 1.1 API (DataInput). Reliability: certain.
 */
#include "jio.h"
#include "rt_ops.h"

#include <stdlib.h>
#include <string.h>

#define DIS(o) ((struct java_io_DataInputStream *)(o))

void java_io_DataInputStream__init__Ljava_io_InputStream_2(jref self, jref in)
{
	DIS(self)->in = in;
}

/* Next byte (0..255); EOFException at the end. */
static jint next(jref self)
{
	if (rt_nchk(DIS(self)->in))
		return 0;
	jint b = jio_read_byte(DIS(self)->in);
	if (b < 0 && !rt_exc)
		rt_throw_new(&java_io_EOFException__class, NULL);
	return b < 0 ? 0 : b;
}

static uint32_t next_n(jref self, int n)
{
	uint32_t v = 0;
	for (int i = 0; i < n && !rt_exc; i++)
		v = (v << 8) | (uint32_t)next(self);
	return v;
}

jint java_io_DataInputStream_read__(jref self)
{
	return rt_nchk(DIS(self)->in) ? 0 : jio_read_byte(DIS(self)->in);
}

jint java_io_DataInputStream_read___3BII(jref self, jref arr, jint off, jint n)
{
	if (rt_nchk(DIS(self)->in))
		return 0;
	jref in = DIS(self)->in;
	RtFn fn = rt_find_method(in->cls, "read", "([BII)I");
	return ((jint(*)(jref, jref, jint, jint))fn)(in, arr, off, n);
}

jint java_io_DataInputStream_readBoolean__(jref self) { return next(self) != 0; }
jint java_io_DataInputStream_readByte__(jref self) { return rt_i2b(next(self)); }
jint java_io_DataInputStream_readUnsignedByte__(jref self) { return next(self); }
jint java_io_DataInputStream_readShort__(jref self) { return rt_i2s((jint)next_n(self, 2)); }
jint java_io_DataInputStream_readUnsignedShort__(jref self) { return (jint)next_n(self, 2); }
jint java_io_DataInputStream_readChar__(jref self) { return (jint)next_n(self, 2); }
jint java_io_DataInputStream_readInt__(jref self) { return (jint)next_n(self, 4); }

jlong java_io_DataInputStream_readLong__(jref self)
{
	uint64_t hi = next_n(self, 4);
	return (jlong)((hi << 32) | next_n(self, 4));
}

void java_io_DataInputStream_readFully___3BII(jref self, jref arr, jint off, jint n)
{
	if (rt_nchk(arr))
		return;
	if (off < 0 || n < 0 || off > RT_ALEN(arr) - n) {
		rt_throw_new(&java_lang_IndexOutOfBoundsException__class, NULL);
		return;
	}
	for (jint i = 0; i < n && !rt_exc; i++)
		RT_ADATA(arr, int8_t)[off + i] = (int8_t)rt_i2b(next(self));
}

void java_io_DataInputStream_readFully___3B(jref self, jref arr)
{
	if (!rt_nchk(arr))
		java_io_DataInputStream_readFully___3BII(self, arr, 0, RT_ALEN(arr));
}

jint java_io_DataInputStream_skipBytes__I(jref self, jint n)
{
	jint i = 0;
	while (i < n && !rt_nchk(DIS(self)->in) && jio_read_byte(DIS(self)->in) >= 0 && !rt_exc)
		i++;
	return i;
}

jref java_io_DataInputStream_readUTF__(jref self)
{
	jint len = (jint)next_n(self, 2);
	if (rt_exc)
		return NULL;
	char *buf = malloc((size_t)len + 1);
	if (!buf)
		rt_fatal("out of memory (readUTF)");
	for (jint i = 0; i < len && !rt_exc; i++)
		buf[i] = (char)next(self);
	jref s = rt_exc ? NULL : rt_string_from_mutf8(buf, (size_t)len);
	free(buf);
	return s;
}

jint java_io_DataInputStream_available__(jref self)
{
	jref in = DIS(self)->in;
	if (rt_nchk(in))
		return 0;
	return ((jint(*)(jref))rt_find_method(in->cls, "available", "()I"))(in);
}

/* mark and reset go to the stream below; one without them has no mark (the default of InputStream). */
void java_io_DataInputStream_mark__I(jref self, jint limit)
{
	jref in = DIS(self)->in;
	if (!rt_nchk(in))
		((void (*)(jref, jint))rt_find_method(in->cls, "mark", "(I)V"))(in, limit);
}

void java_io_DataInputStream_reset__(jref self)
{
	jref in = DIS(self)->in;
	if (!rt_nchk(in))
		((void (*)(jref))rt_find_method(in->cls, "reset", "()V"))(in);
}

void java_io_DataInputStream_close__(jref self)
{
	jref in = DIS(self)->in;
	if (in)
		((void (*)(jref))rt_find_method(in->cls, "close", "()V"))(in);
}

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod dis_methods[] = {
	M("read", "()I", java_io_DataInputStream_read__),
	M("read", "([BII)I", java_io_DataInputStream_read___3BII),
	M("readBoolean", "()Z", java_io_DataInputStream_readBoolean__),
	M("readByte", "()B", java_io_DataInputStream_readByte__),
	M("readUnsignedByte", "()I", java_io_DataInputStream_readUnsignedByte__),
	M("readShort", "()S", java_io_DataInputStream_readShort__),
	M("readUnsignedShort", "()I", java_io_DataInputStream_readUnsignedShort__),
	M("readChar", "()C", java_io_DataInputStream_readChar__),
	M("readInt", "()I", java_io_DataInputStream_readInt__),
	M("readLong", "()J", java_io_DataInputStream_readLong__),
	M("readFully", "([BII)V", java_io_DataInputStream_readFully___3BII),
	M("readFully", "([B)V", java_io_DataInputStream_readFully___3B),
	M("skipBytes", "(I)I", java_io_DataInputStream_skipBytes__I),
	M("readUTF", "()Ljava/lang/String;", java_io_DataInputStream_readUTF__),
	M("available", "()I", java_io_DataInputStream_available__),
	M("close", "()V", java_io_DataInputStream_close__),
	M("mark", "(I)V", java_io_DataInputStream_mark__I),
	M("reset", "()V", java_io_DataInputStream_reset__),
};
static const uint16_t dis_refs[] = {offsetof(struct java_io_DataInputStream, in)};

RtClass java_io_DataInputStream__class = {
	.name = "java/io/DataInputStream", .super = &java_io_InputStream__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_io_DataInputStream), .refs = dis_refs, .nrefs = 1,
	.methods = dis_methods, .nmethods = sizeof(dis_methods) / sizeof(dis_methods[0]), .init_state = RT_INIT_DONE,
};
