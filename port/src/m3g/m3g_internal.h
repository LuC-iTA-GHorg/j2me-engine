/*
 * m3g_internal.h - shared declarations of the M3G loader modules (not part of the public API).
 *
 * Holds the byte reader (all numbers of the file format are little-endian) and the loading context.
 */
#ifndef M3G_INTERNAL_H
#define M3G_INTERNAL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m3g_types.h"

typedef struct M3GReader {
    const uint8_t *p;
    size_t n, pos;
    int err;
} M3GReader;

typedef struct M3GLoadCtx {
    M3GObject **objs;       /* index -> object, grown while loading */
    uint8_t *referenced;    /* index -> 1 when another object points to it */
    uint32_t count, cap;    /* objects stored so far (the next index is count + 1) */
    uint32_t cur;           /* index of the object being read */
    uint32_t chunk_type;    /* object type number of the chunk being read */
    M3GFile *file;
    char err[160];
} M3GLoadCtx;

typedef M3GObject *(*M3GParseFn)(M3GLoadCtx *c, M3GReader *r);

static inline uint32_t m3g_rd_u8(M3GReader *r)
{
    if (r->pos + 1 > r->n) {
        r->err = 1;
        return 0;
    }
    return r->p[r->pos++];
}

static inline uint32_t m3g_rd_u16(M3GReader *r)
{
    uint32_t lo = m3g_rd_u8(r);
    return lo | (m3g_rd_u8(r) << 8);
}

static inline uint32_t m3g_rd_u32(M3GReader *r)
{
    uint32_t lo = m3g_rd_u16(r);
    return lo | (m3g_rd_u16(r) << 16);
}

static inline float m3g_rd_f32(M3GReader *r)
{
    uint32_t u = m3g_rd_u32(r);
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}

/* Boolean: 0 or 1, anything else is a format error. */
static inline int m3g_rd_bool(M3GReader *r)
{
    uint32_t v = m3g_rd_u8(r);
    if (v > 1) {
        r->err = 1;
    }
    return (int)v;
}

int m3g_fail(M3GLoadCtx *c, const char *fmt, ...);

/* Object3D data (user id, animation track references, user parameters). Returns 0 on success. */
int m3g_parse_object3d(M3GLoadCtx *c, M3GReader *r, M3GObject *o);
/* Transformable and Node data. */
int m3g_parse_xform(M3GReader *r, M3GXform *xf);
int m3g_parse_node(M3GLoadCtx *c, M3GReader *r, M3GNode *n);
/* Reads an ObjectIndex; 0 gives NULL. want = expected M3G_T_* or -1 for any object; sets r->err on error. */
M3GObject *m3g_rd_ref(M3GLoadCtx *c, M3GReader *r, int want);
void *m3g_calloc_obj(M3GLoadCtx *c, size_t size, int type);

/* Per-type parsers (m3g_parse_*.c). Each returns a new object or NULL with c->err set. */
M3GObject *m3g_parse_generic(M3GLoadCtx *c, M3GReader *r);   /* animation objects: header only, rest skipped */
M3GObject *m3g_parse_skipped_node(M3GLoadCtx *c, M3GReader *r); /* Sprite, MorphingMesh, SkinnedMesh: Node data only */
M3GObject *m3g_parse_group(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_world(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_camera(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_light(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_background(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_image2d(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_texture2d(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_appearance(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_compositing(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_polygon(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_material(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_fog(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_vertex_array(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_vertex_buffer(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_strip_array(M3GLoadCtx *c, M3GReader *r);
M3GObject *m3g_parse_mesh(M3GLoadCtx *c, M3GReader *r);

/* Frees an object and what it owns (not the objects it points to). */
void m3g_object_free(M3GObject *o);

#endif
