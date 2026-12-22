/*
 * m3gview_dump.c - text dump of the object tree of an M3G file.
 */
#include <stdio.h>

#include "m3gview.h"

static void dump_image(const M3GImage2D *im)
{
    printf(" format=%d %dx%d", im->format, im->width, im->height);
}

void positions_box(const M3GVertexBuffer *vb, float lo[3], float hi[3])
{
    const M3GVertexArray *pa = vb->positions;
    uint32_t i;
    int k;
    for (k = 0; k < 3; k++) {
        lo[k] = 1e30f;
        hi[k] = -1e30f;
    }
    for (i = 0; i < pa->count; i++) {
        for (k = 0; k < 3; k++) {
            float v = (k < pa->comp_count ? pa->data[i * pa->comp_count + (uint32_t)k] : 0) * vb->pos_scale + vb->pos_bias[k];
            if (v < lo[k]) lo[k] = v;
            if (v > hi[k]) hi[k] = v;
        }
    }
}

static void dump_bbox(const M3GVertexBuffer *vb)
{
    float lo[3], hi[3];
    positions_box(vb, lo, hi);
    printf(" bbox=[%g..%g, %g..%g, %g..%g]", lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
}

static void dump_mesh(const M3GMesh *m)
{
    uint32_t i, tris = 0;
    for (i = 0; i < m->nsub; i++) {
        const M3GStripArray *s = m->sub[i].indices;
        uint32_t k;
        for (k = 0; k < s->nstrips; k++) tris += s->strip_len[k] - 2;
    }
    printf(" vb=#%u submeshes=%u triangles=%u", m->vb->o.index, m->nsub, tris);
    dump_bbox(m->vb);
    for (i = 0; i < m->nsub; i++) {
        const M3GAppearance *a = m->sub[i].appearance;
        printf("\n        sub%u: app=#%u", i, a ? a->o.index : 0);
        if (a) {
            printf(" layer=%d material=%s", a->layer, a->material ? "yes" : "no");
            if (a->compositing) printf(" blend=%d athr=%d depthtest=%d", a->compositing->blending,
                                       a->compositing->alpha_threshold, a->compositing->depth_test);
            if (a->polygon) printf(" cull=%d wind=%d shade=%d persp=%d", a->polygon->culling, a->polygon->winding,
                                   a->polygon->shading, a->polygon->perspective_correction);
            if (a->ntex) printf(" tex=#%u(img #%u func=%d wrap=%d,%d)", a->tex[0]->o.index, a->tex[0]->image->o.index,
                                a->tex[0]->blending, a->tex[0]->wrap_s, a->tex[0]->wrap_t);
        }
    }
}

static void dump_vb(const M3GVertexBuffer *vb)
{
    printf(" pos=#%u(n=%u,%dx%d) scale=%g bias=(%g,%g,%g)", vb->positions->o.index, vb->positions->count,
           vb->positions->comp_count, vb->positions->comp_size * 8, vb->pos_scale, vb->pos_bias[0], vb->pos_bias[1],
           vb->pos_bias[2]);
    printf(" normals=%s colors=%s texcoords=%u", vb->normals ? "yes" : "no", vb->colors ? "yes" : "no", vb->ntex);
    if (vb->ntex) printf("(scale=%g bias=%g,%g)", vb->tex[0].scale, vb->tex[0].bias[0], vb->tex[0].bias[1]);
}

static void dump_one(const M3GObject *o)
{
    printf("#%-4u %-19s id=%u", o->index, m3g_type_name(o->type), o->user_id);
    switch (o->type) {
    case M3G_T_IMAGE2D: dump_image((const M3GImage2D *)o); break;
    case M3G_T_MESH: dump_mesh((const M3GMesh *)o); break;
    case M3G_T_VERTEX_BUFFER: dump_vb((const M3GVertexBuffer *)o); break;
    case M3G_T_STRIP_ARRAY:
        printf(" indices=%u strips=%u", ((const M3GStripArray *)o)->nindices, ((const M3GStripArray *)o)->nstrips);
        break;
    case M3G_T_CAMERA: {
        const M3GCamera *c = (const M3GCamera *)o;
        printf(" proj=%d fovy=%g aspect=%g near=%g far=%g", c->proj_type, c->fovy, c->aspect, c->near_d, c->far_d);
        break;
    }
    case M3G_T_WORLD: {
        const M3GWorld *w = (const M3GWorld *)o;
        printf(" children=%u camera=#%u background=#%u", w->g.nchildren, w->active_camera ? w->active_camera->n.o.index : 0,
               w->background ? w->background->o.index : 0);
        break;
    }
    case M3G_T_BACKGROUND: {
        const M3GBackground *b = (const M3GBackground *)o;
        printf(" color=%02X%02X%02X%02X colorclear=%d depthclear=%d", b->color[0], b->color[1], b->color[2], b->color[3],
               b->color_clear, b->depth_clear);
        break;
    }
    default: break;
    }
    printf("\n");
}

int dump_file(const M3GFile *f, int verbose)
{
    uint32_t i, counts[256] = {0}, unknown = 0;
    printf("M3G %d.%d, %u objects, %u roots, authoring: %s\n", f->version[0], f->version[1], f->count, f->nroots, f->authoring);
    for (i = 1; i <= f->count; i++) {
        const M3GObject *o = f->objs[i];
        counts[o->type]++;
        if (o->type > M3G_T_WORLD) unknown++;
        if (verbose || o->type == M3G_T_MESH || o->type == M3G_T_WORLD || o->type == M3G_T_CAMERA ||
            o->type == M3G_T_IMAGE2D || o->type == M3G_T_BACKGROUND || o->type == M3G_T_GROUP) {
            dump_one(o);
        }
    }
    printf("-- summary --\n");
    for (i = 0; i < 256; i++) {
        if (counts[i]) printf("%-19s %u\n", m3g_type_name((int)i), counts[i]);
    }
    printf("roots:");
    for (i = 0; i < f->nroots; i++) printf(" #%u(%s)", f->roots[i]->index, m3g_type_name(f->roots[i]->type));
    printf("\n");
    return (int)unknown;
}
