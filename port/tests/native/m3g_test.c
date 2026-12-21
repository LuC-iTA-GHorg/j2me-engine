/*
 * m3g_test.c - tests of the M3G file loader with small files built here (no game data): a VertexBuffer whose
 * arrays have the same vertex count loads; one whose colours or texture coordinates have fewer vertices than the
 * positions is refused, as the API refuses it (JSR-184 VertexBuffer.setColors / setTexCoords:
 * IllegalArgumentException when the vertex count differs), because the renderer reads every array per position.
 * Also the defaults of a CompositingMode made with new (m3g_compositing_create).
 */
#include "check.h"
#include "m3g.h"
#include "m3g_inflate.h"

#include <string.h>

typedef struct {
	uint8_t d[1024];
	size_t n;
} Buf;

static void u8(Buf *b, unsigned v) { b->d[b->n++] = (uint8_t)v; }
static void u16(Buf *b, unsigned v) { u8(b, v & 0xFF); u8(b, v >> 8); }
static void u32(Buf *b, uint32_t v) { u16(b, v & 0xFFFF); u16(b, v >> 16); }

static void f32(Buf *b, float f)
{
	uint32_t v;
	memcpy(&v, &f, 4);
	u32(b, v);
}

/* Object3D data without animation tracks and user parameters. */
static void object3d(Buf *b) { u32(b, 0); u32(b, 0); u32(b, 0); }

/* Appends an uncompressed section holding the object chunks of `objs`. */
static void section(Buf *file, const Buf *objs)
{
	size_t at = file->n;
	u8(file, 0);
	u32(file, (uint32_t)(objs->n + 13));
	u32(file, (uint32_t)objs->n);
	memcpy(file->d + file->n, objs->d, objs->n);
	file->n += objs->n;
	u32(file, m3g_adler32(1, file->d + at, file->n - at));
}

/* Object chunk: type, length, data. */
static void chunk(Buf *objs, int type, const Buf *data)
{
	u8(objs, (unsigned)type);
	u32(objs, (uint32_t)data->n);
	memcpy(objs->d + objs->n, data->d, data->n);
	objs->n += data->n;
}

static void vertex_array(Buf *objs, int comps, int count)
{
	Buf a = {{0}, 0};
	object3d(&a);
	u8(&a, 1);                  /* one byte per component */
	u8(&a, (unsigned)comps);
	u8(&a, 0);                  /* no delta encoding */
	u16(&a, (unsigned)count);
	for (int i = 0; i < comps * count; i++)
		u8(&a, (unsigned)i);
	chunk(objs, 20, &a);
}

/* VertexBuffer (object 5) on positions (object 2, 3 vertices), colours (3) and texture coordinates (4). */
static void vertex_buffer(Buf *objs, int colours, int texcoords)
{
	Buf vb = {{0}, 0};
	vertex_array(objs, 3, 3);
	vertex_array(objs, 3, colours);
	vertex_array(objs, 2, texcoords);
	object3d(&vb);
	u32(&vb, 0xFFFFFFFFu);           /* default colour */
	u32(&vb, 2);
	f32(&vb, 0); f32(&vb, 0); f32(&vb, 0); f32(&vb, 1);
	u32(&vb, 0);                     /* no normals */
	u32(&vb, 3);
	u32(&vb, 1);                     /* one texture coordinate array */
	u32(&vb, 4);
	f32(&vb, 0); f32(&vb, 0); f32(&vb, 0); f32(&vb, 1);
	chunk(objs, 21, &vb);
}

static int load(int colours, int texcoords)
{
	static const uint8_t id[12] = {0xAB, 0x4A, 0x53, 0x52, 0x31, 0x38, 0x34, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};
	static Buf file;
	Buf head = {{0}, 0}, h = {{0}, 0}, objs = {{0}, 0};
	M3GFile *m = NULL;
	char err[160];
	vertex_buffer(&objs, colours, texcoords);
	u8(&h, 1); u8(&h, 0); u8(&h, 0); /* version 1.0, no external references */
	u32(&h, (uint32_t)(12 + (5 + 12 + 13) + (objs.n + 13)));
	u32(&h, 0);
	u8(&h, 0);                       /* empty authoring field: the header object is 12 bytes */
	chunk(&head, 0, &h);
	memcpy(file.d, id, 12);
	file.n = 12;
	section(&file, &head);
	section(&file, &objs);
	int rc = m3g_load(file.d, file.n, &m, err, sizeof err);
	m3g_file_free(m);
	return rc;
}

/* CompositingMode(): the defaults of JSR-184 (REPLACE, threshold 0, depth test and write on). */
static void compositing_defaults(void)
{
	M3GCompositing *c = m3g_compositing_create();
	CHECK(c != NULL);
	CHECK_EQ(c->o.type, M3G_T_COMPOSITING);
	CHECK_EQ(c->blending, M3G_BLEND_REPLACE);
	CHECK_EQ(c->alpha_threshold, 0);
	CHECK_EQ(c->depth_test, 1);
	CHECK_EQ(c->depth_write, 1);
	CHECK_EQ(c->color_write, 1);
	CHECK_EQ(c->alpha_write, 1);
	m3g_compositing_free(c);
}

int main(void)
{
	CHECK_EQ(load(3, 3), 0);
	CHECK_EQ(load(1, 3), -1);
	CHECK_EQ(load(3, 2), -1);
	compositing_defaults();
	return checks_report("m3g_test");
}
