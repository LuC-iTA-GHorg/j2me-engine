/*
 * m3g_mesh.c - Graphics3D.render(Node, Transform): scene traversal and conversion of meshes to screen triangles.
 *
 * Source: JSR-184 v1.1 javadoc: Graphics3D.render(Node, Transform) (the node's own transformation is ignored and
 * replaced by the given local-to-world transform; ancestors are ignored; descendants are rendered with their
 * transformations; alpha factors multiply; Camera and Light descendants are ignored), VertexBuffer (v' = s*v + b),
 * PolygonMode (culling, winding), CompositingMode (blending, alpha threshold), Texture2D (REPLACE and MODULATE).
 * Not implemented: lighting (Material is ignored: vertices are unlit), fog, multitexturing (unit 0 only),
 * texture wrapping beyond one tile (CLAMP/REPEAT outside 0..1), Sprite3D, skinning, morphing. Perspective correction
 * (PolygonMode hint) is approximated by splitting steep triangles in clip space.
 * Status: certain for what is implemented.
 */
#include <math.h>
#include <string.h>

#include "m3g_renderer.h"
#include <stdlib.h>

/* Everything a submesh needs to turn triangles into queue entries. */
typedef struct SubState {
    int layer, blended, blend, linear, alpha_key, cull_back, cull_front, ccw_front, min_alpha, persp;
    M3GImage2D *image;
    int replace_tex;            /* Texture2D function REPLACE: vertex color is ignored */
    int has_texm;
    M3GMatrix texm;
    float alpha;
} SubState;

static uint8_t to_byte(float f)
{
    return (uint8_t)(f <= 0.0f ? 0 : f >= 1.0f ? 255 : f * 255.0f + 0.5f);
}

/* Position, texture coordinate and color of every vertex of the buffer, already in clip space. */
static M3GVert *build_vertices(const M3GVertexBuffer *vb, const M3GMatrix *mvp, float alpha)
{
    const M3GVertexArray *pa = vb->positions, *ca = vb->colors;
    const M3GVertexArray *ta = vb->ntex ? vb->tex[0].array : NULL;
    M3GVert *out = (M3GVert *)calloc(pa->count + 1, sizeof *out);
    uint32_t i;
    for (i = 0; out && i < pa->count; i++) {
        const int16_t *p = pa->data + (size_t)i * pa->comp_count;
        float pos[4] = {p[0] * vb->pos_scale + vb->pos_bias[0], p[1] * vb->pos_scale + vb->pos_bias[1], 0.0f, 1.0f};
        int k;
        pos[2] = (pa->comp_count > 2 ? p[2] : 0) * vb->pos_scale + vb->pos_bias[2];
        m3g_mat_apply(mvp, pos, out[i].clip);
        for (k = 0; k < 4; k++) {
            out[i].col[k] = vb->default_color[k] / 255.0f;
        }
        if (ca) {
            const int16_t *c = ca->data + (size_t)i * ca->comp_count;
            for (k = 0; k < ca->comp_count && k < 4; k++) out[i].col[k] = (c[k] & 0xFF) / 255.0f;
            if (ca->comp_count < 4) out[i].col[3] = 1.0f;
        }
        out[i].col[3] *= alpha;
        if (ta) {
            const int16_t *t = ta->data + (size_t)i * ta->comp_count;
            out[i].u = t[0] * vb->tex[0].scale + vb->tex[0].bias[0];
            out[i].v = t[1] * vb->tex[0].scale + vb->tex[0].bias[1];
        }
    }
    return out;
}

static int has_alpha_format(int format)
{
    return format == M3G_IMG_ALPHA || format == M3G_IMG_LUMINANCE_ALPHA || format == M3G_IMG_RGBA;
}

static void fill_blend(SubState *st, const M3GCompositing *cm)
{
    int blending = cm ? cm->blending : M3G_BLEND_REPLACE, thr = cm ? cm->alpha_threshold : 0;
    st->blended = blending != M3G_BLEND_REPLACE;
    st->min_alpha = thr;
    st->blend = blending == M3G_BLEND_ALPHA ? 1 : blending == M3G_BLEND_ALPHA_ADD ? 2 : st->blended ? 3 : 0;
    if (!st->blended && thr > 0) {
        st->blend = 1;                      /* alpha test: fragments below the threshold vanish, the others are opaque */
        st->alpha_key = thr | 0x100;
    } else {
        st->alpha_key = thr;
    }
}

static int fill_state(SubState *st, const M3GMesh *m, const M3GAppearance *a, float alpha)
{
    const M3GTexture2D *t = (a->ntex > 0 && m->vb->ntex > 0) ? a->tex[0] : NULL;
    memset(st, 0, sizeof *st);
    st->alpha = alpha;
    st->layer = a->layer;
    st->cull_back = !a->polygon || a->polygon->culling == M3G_CULL_BACK;
    st->cull_front = a->polygon && a->polygon->culling == M3G_CULL_FRONT;
    st->ccw_front = !a->polygon || a->polygon->winding == M3G_WINDING_CCW;
    st->persp = a->polygon && a->polygon->perspective_correction;
    fill_blend(st, a->compositing);
    if (t && t->image) {
        M3GMatrix id;
        st->image = t->image;
        st->linear = t->image_filter == M3G_FILTER_LINEAR;
        st->replace_tex = t->blending == M3G_FUNC_REPLACE;
        m3g_xform_composite(&t->xf, &st->texm);
        m3g_mat_identity(&id);
        st->has_texm = memcmp(&st->texm, &id, sizeof id) != 0;
    }
    return 1;
}

static void transform_uv(const SubState *st, M3GVert *v)
{
    float in[4] = {v->u, v->v, 0.0f, 1.0f}, out[4];
    m3g_mat_apply(&st->texm, in, out);
    v->u = out[0] / out[3];
    v->v = out[1] / out[3];
}

/* Fills a queue entry from a screen-space triangle. */
static void push_triangle(struct M3GRenderer *r, const SubState *st, const M3GVert *const v[3], const float *sx,
                          const float *sy, float depth)
{
    M3GTri *t = m3g_queue_push(r);
    int k, textured_alpha = st->replace_tex && st->image && has_alpha_format(st->image->format);
    if (!t) {
        return;
    }
    for (k = 0; k < 3; k++) {
        t->x[k] = sx[k] + M3G_SDL_BIAS;
        t->y[k] = sy[k] + M3G_SDL_BIAS;
        t->u[k] = v[k]->u;
        t->v[k] = v[k]->v;
        t->col[k][0] = t->col[k][1] = t->col[k][2] = 255;
        if (!st->replace_tex) {
            t->col[k][0] = to_byte(v[k]->col[0]);
            t->col[k][1] = to_byte(v[k]->col[1]);
            t->col[k][2] = to_byte(v[k]->col[2]);
        }
        t->col[k][3] = (textured_alpha || (!st->blended && !st->image)) ? 255 : to_byte(v[k]->col[3]);
    }
    t->depth = depth;
    t->layer = (int16_t)st->layer;
    t->blended = (uint8_t)st->blended;
    t->blend = (uint8_t)st->blend;
    t->linear = (uint8_t)st->linear;
    t->alpha_key = (uint16_t)st->alpha_key;
    t->image = st->image;
}

static M3GVert midpoint(const M3GVert *a, const M3GVert *b)
{
    M3GVert m;
    int i;
    for (i = 0; i < 4; i++) {
        m.clip[i] = 0.5f * (a->clip[i] + b->clip[i]);
        m.col[i] = 0.5f * (a->col[i] + b->col[i]);
    }
    m.u = 0.5f * (a->u + b->u);
    m.v = 0.5f * (a->v + b->v);
    return m;
}

/* Projects a clipped triangle (all w > 0) and queues it. SDL maps textures linearly in screen space, so a triangle
 * whose depth varies a lot is first split in four in clip space, where linear interpolation of the attributes is
 * exact; this keeps the texture error small for large, steeply viewed triangles. */
static void emit_projected(struct M3GRenderer *r, const SubState *st, const M3GVert *a, const M3GVert *b, const M3GVert *c,
                           int level)
{
    const M3GVert *v[3] = {a, b, c};
    float sx[3], sy[3], sz[3], area, wmin, wmax, ext;
    int i, front;
    for (i = 0; i < 3; i++) {
        float iw = 1.0f / v[i]->clip[3];
        sx[i] = (r->vp[0] + r->vp[2] * 0.5f * (1.0f + v[i]->clip[0] * iw)) * (float)r->scale;
        sy[i] = (r->vp[1] + r->vp[3] * 0.5f * (1.0f - v[i]->clip[1] * iw)) * (float)r->scale;
        sz[i] = v[i]->clip[2] * iw;
    }
    area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
    front = (area < 0.0f) == (st->ccw_front != 0);          /* y points down on the screen */
    if (area == 0.0f || (!front && st->cull_back) || (front && st->cull_front)) {
        return;
    }
    wmin = fminf(a->clip[3], fminf(b->clip[3], c->clip[3]));
    wmax = fmaxf(a->clip[3], fmaxf(b->clip[3], c->clip[3]));
    ext = fmaxf(fmaxf(sx[0], fmaxf(sx[1], sx[2])) - fminf(sx[0], fminf(sx[1], sx[2])),
                fmaxf(sy[0], fmaxf(sy[1], sy[2])) - fminf(sy[0], fminf(sy[1], sy[2])));
    if (st->persp && level < 4 && wmax > wmin * 1.15f && ext > 12.0f * (float)r->scale) {
        M3GVert ab = midpoint(a, b), bc = midpoint(b, c), ca = midpoint(c, a);
        emit_projected(r, st, a, &ab, &ca, level + 1);
        emit_projected(r, st, &ab, b, &bc, level + 1);
        emit_projected(r, st, &ca, &bc, c, level + 1);
        emit_projected(r, st, &ab, &bc, &ca, level + 1);
        return;
    }
    if (!st->image && st->min_alpha > 0 && a->col[3] * 255.0f < (float)st->min_alpha) {
        return;
    }
    push_triangle(r, st, v, sx, sy, (sz[0] + sz[1] + sz[2]) / 3.0f);
}

/* Clips one triangle against the view volume and queues what is left. */
static void emit_triangle(struct M3GRenderer *r, const SubState *st, const M3GVert *tri)
{
    M3GVert in[3], poly[M3G_POLY_MAX];
    int n, i;
    memcpy(in, tri, sizeof in);
    if (st->has_texm) {
        for (i = 0; i < 3; i++) transform_uv(st, &in[i]);
    }
    n = m3g_clip_polygon(in, 3, poly);
    for (i = 1; i + 1 < n; i++) {
        emit_projected(r, st, &poly[0], &poly[i], &poly[i + 1], 0);
    }
}

static void draw_strips(struct M3GRenderer *r, const SubState *st, const M3GStripArray *sa, const M3GVert *vv, uint32_t nv)
{
    uint32_t s, base = 0, i;
    for (s = 0; s < sa->nstrips; s++) {
        for (i = 0; i + 2 < sa->strip_len[s]; i++) {
            uint32_t a = sa->indices[base + i], b = sa->indices[base + i + 1], c = sa->indices[base + i + 2];
            M3GVert tri[3];
            if (a >= nv || b >= nv || c >= nv) {
                continue;
            }
            if (i & 1) {                    /* odd triangles of a strip are flipped to keep the winding */
                uint32_t t = a;
                a = b;
                b = t;
            }
            tri[0] = vv[a];
            tri[1] = vv[b];
            tri[2] = vv[c];
            emit_triangle(r, st, tri);
        }
        base += sa->strip_len[s];
    }
}

static void draw_mesh(struct M3GRenderer *r, const M3GMesh *m, const M3GMatrix *to_world, float alpha)
{
    M3GMatrix mvp;
    M3GVert *vv;
    uint32_t i;
    if (!m->vb || !m->vb->positions) {
        return;
    }
    m3g_mat_mul(&mvp, &r->pv, to_world);
    vv = build_vertices(m->vb, &mvp, alpha);
    for (i = 0; vv && i < m->nsub; i++) {
        SubState st;
        if (!m->sub[i].appearance || !m->sub[i].indices) {
            continue;                       /* a submesh without an Appearance is not rendered */
        }
        fill_state(&st, m, m->sub[i].appearance, alpha);
        draw_strips(r, &st, m->sub[i].indices, vv, m->vb->positions->count);
    }
    free(vv);
}

static void walk(struct M3GRenderer *r, const M3GNode *n, const M3GMatrix *to_world, float alpha)
{
    uint32_t i;
    if (!n->enable_render) {
        return;
    }
    alpha *= n->alpha_factor / 255.0f;
    if (n->o.type == M3G_T_MESH) {
        draw_mesh(r, (const M3GMesh *)n, to_world, alpha);
    } else if (n->o.type == M3G_T_GROUP || n->o.type == M3G_T_WORLD) {
        const M3GGroup *g = (const M3GGroup *)n;
        for (i = 0; i < g->nchildren; i++) {
            M3GMatrix local, child;
            m3g_xform_composite(&g->children[i]->xf, &local);
            m3g_mat_mul(&child, to_world, &local);
            walk(r, g->children[i], &child, alpha);
        }
    }
}

int m3g_render(struct M3GRenderer *r, const M3GNode *node, const M3GMatrix *to_world)
{
    M3GMatrix proj, m;
    if (!r->bound || !r->cam || !r->have_camera || !node || !m3g_camera_projection(r->cam, &proj)) {
        return -1;
    }
    m3g_mat_mul(&r->pv, &proj, &r->view);
    if (to_world) {
        m = *to_world;
    } else {
        m3g_mat_identity(&m);
    }
    walk(r, node, &m, 1.0f);
    return 0;
}
