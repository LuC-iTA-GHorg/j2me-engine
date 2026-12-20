/*
 * m3g_parse_geom.c - geometry classes: VertexArray, VertexBuffer, TriangleStripArray, Mesh.
 *
 * Source: JSR-184 v1.1 file format specification, sections 11.16, 11.27, 11.28, 11.29.
 * Status: certain (strip-length and delta rules are written in the specification; checked on the target game's file).
 */
#include "m3g_internal.h"

M3GObject *m3g_parse_vertex_array(M3GLoadCtx *c, M3GReader *r)
{
    M3GVertexArray *va = (M3GVertexArray *)m3g_calloc_obj(c, sizeof *va, M3G_T_VERTEX_ARRAY);
    int encoding;
    size_t total, i;
    int16_t acc[4] = {0, 0, 0, 0};
    if (!va || m3g_parse_object3d(c, r, &va->o) != 0) {
        return NULL;
    }
    va->comp_size = (uint8_t)m3g_rd_u8(r);
    va->comp_count = (uint8_t)m3g_rd_u8(r);
    encoding = (int)m3g_rd_u8(r);
    va->count = m3g_rd_u16(r);
    if (r->err || (va->comp_size != 1 && va->comp_size != 2) || va->comp_count < 2 || va->comp_count > 4 || encoding > 1) {
        return NULL;
    }
    total = (size_t)va->count * va->comp_count;
    if (total * va->comp_size > r->n - r->pos) {
        return NULL;
    }
    va->data = (int16_t *)calloc(total + 1, sizeof *va->data);
    for (i = 0; va->data && i < total; i++) {
        int k = (int)(i % va->comp_count);
        int16_t v = (va->comp_size == 1) ? (int16_t)(int8_t)m3g_rd_u8(r) : (int16_t)m3g_rd_u16(r);
        if (encoding == 1) {
            acc[k] = (int16_t)(acc[k] + v);
            v = acc[k];
            if (va->comp_size == 1) {
                v = (int16_t)(int8_t)v;
            }
        }
        va->data[i] = v;
    }
    return (r->err || !va->data) ? NULL : &va->o;
}

/* Every array of a VertexBuffer has the same vertex count (JSR-184 VertexBuffer.setPositions, setNormals, setColors,
 * setTexCoords throw IllegalArgumentException otherwise): the renderer reads all of them for every position. */
static int same_counts(const M3GVertexBuffer *vb)
{
    const M3GVertexArray *a[3 + M3G_MAX_TEXCOORDS] = {vb->positions, vb->normals, vb->colors};
    uint32_t i, n = 0;
    for (i = 0; i < vb->ntex; i++) a[3 + i] = vb->tex[i].array;
    for (i = 0; i < 3 + vb->ntex; i++) {
        if (a[i] && n && a[i]->count != n) {
            return 0;
        }
        if (a[i]) n = a[i]->count;
    }
    return 1;
}

M3GObject *m3g_parse_vertex_buffer(M3GLoadCtx *c, M3GReader *r)
{
    M3GVertexBuffer *vb = (M3GVertexBuffer *)m3g_calloc_obj(c, sizeof *vb, M3G_T_VERTEX_BUFFER);
    uint32_t i;
    int k;
    if (!vb || m3g_parse_object3d(c, r, &vb->o) != 0) {
        return NULL;
    }
    for (k = 0; k < 4; k++) vb->default_color[k] = (uint8_t)m3g_rd_u8(r);
    vb->positions = (M3GVertexArray *)m3g_rd_ref(c, r, M3G_T_VERTEX_ARRAY);
    for (k = 0; k < 3; k++) vb->pos_bias[k] = m3g_rd_f32(r);
    vb->pos_scale = m3g_rd_f32(r);
    vb->normals = (M3GVertexArray *)m3g_rd_ref(c, r, M3G_T_VERTEX_ARRAY);
    vb->colors = (M3GVertexArray *)m3g_rd_ref(c, r, M3G_T_VERTEX_ARRAY);
    vb->ntex = m3g_rd_u32(r);
    if (r->err || vb->ntex > M3G_MAX_TEXCOORDS) {
        return NULL;
    }
    for (i = 0; i < vb->ntex; i++) {
        vb->tex[i].array = (M3GVertexArray *)m3g_rd_ref(c, r, M3G_T_VERTEX_ARRAY);
        for (k = 0; k < 3; k++) vb->tex[i].bias[k] = m3g_rd_f32(r);
        vb->tex[i].scale = m3g_rd_f32(r);
    }
    return (r->err || !same_counts(vb)) ? NULL : &vb->o;
}

/* Reads `n` indices of the given width code (0 = u32, 1 = u8, 2 = u16). */
static uint32_t rd_index(M3GReader *r, int width)
{
    return width == 0 ? m3g_rd_u32(r) : width == 1 ? m3g_rd_u8(r) : m3g_rd_u16(r);
}

static int read_strip_indices(M3GReader *r, M3GStripArray *sa, int encoding)
{
    int width = encoding & 0x7F;
    uint32_t i;
    if (width > 2 || (encoding & 0x80 ? 0 : encoding > 2)) {
        return -1;
    }
    if (encoding & 0x80) {
        sa->nindices = m3g_rd_u32(r);
        if (r->err || sa->nindices > r->n - r->pos) {
            return -1;
        }
        sa->indices = (uint32_t *)calloc(sa->nindices + 1, sizeof *sa->indices);
        for (i = 0; sa->indices && i < sa->nindices; i++) {
            sa->indices[i] = rd_index(r, width);
        }
        return sa->indices ? 0 : -1;
    }
    sa->nindices = rd_index(r, width);      /* implicit: the start index; expanded once the strip lengths are known */
    return 0;
}

M3GObject *m3g_parse_strip_array(M3GLoadCtx *c, M3GReader *r)
{
    M3GStripArray *sa = (M3GStripArray *)m3g_calloc_obj(c, sizeof *sa, M3G_T_STRIP_ARRAY);
    int encoding;
    uint32_t i, start = 0, total = 0;
    if (!sa || m3g_parse_object3d(c, r, &sa->o) != 0) {
        return NULL;
    }
    encoding = (int)m3g_rd_u8(r);
    if (read_strip_indices(r, sa, encoding) != 0) {
        return NULL;
    }
    if (!(encoding & 0x80)) {
        start = sa->nindices;
        sa->nindices = 0;
    }
    sa->nstrips = m3g_rd_u32(r);
    if (r->err || sa->nstrips > (r->n - r->pos) / 4) {
        return NULL;
    }
    sa->strip_len = (uint32_t *)calloc(sa->nstrips + 1, sizeof *sa->strip_len);
    for (i = 0; sa->strip_len && i < sa->nstrips; i++) {
        sa->strip_len[i] = m3g_rd_u32(r);
        total += sa->strip_len[i];
    }
    if (r->err || !sa->strip_len || (sa->indices && total != sa->nindices) || total > 1000000u) {
        return NULL;
    }
    if (!sa->indices) {
        sa->nindices = total;
        sa->indices = (uint32_t *)calloc(total + 1, sizeof *sa->indices);
        for (i = 0; sa->indices && i < total; i++) {
            sa->indices[i] = start + i;
        }
    }
    return sa->indices ? &sa->o : NULL;
}

M3GObject *m3g_parse_mesh(M3GLoadCtx *c, M3GReader *r)
{
    M3GMesh *m = (M3GMesh *)m3g_calloc_obj(c, sizeof *m, M3G_T_MESH);
    uint32_t i;
    if (!m || m3g_parse_node(c, r, &m->n) != 0) {
        return NULL;
    }
    m->vb = (M3GVertexBuffer *)m3g_rd_ref(c, r, M3G_T_VERTEX_BUFFER);
    m->nsub = m3g_rd_u32(r);
    if (r->err || !m->vb || m->nsub == 0 || m->nsub > (r->n - r->pos) / 8) {
        return NULL;
    }
    m->sub = (M3GSubmesh *)calloc(m->nsub, sizeof *m->sub);
    for (i = 0; m->sub && i < m->nsub; i++) {
        m->sub[i].indices = (M3GStripArray *)m3g_rd_ref(c, r, M3G_T_STRIP_ARRAY);
        m->sub[i].appearance = (M3GAppearance *)m3g_rd_ref(c, r, M3G_T_APPEARANCE);
    }
    return (r->err || !m->sub) ? NULL : &m->n.o;
}
