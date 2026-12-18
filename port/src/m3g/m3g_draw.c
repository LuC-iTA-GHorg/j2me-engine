/*
 * m3g_draw.c - triangle queue, depth sorting and drawing with SDL_RenderGeometry.
 *
 * Source: JSR-184 v1.1 javadoc (Appearance.setLayer: lower layers first and, inside a layer, opaque (REPLACE) before
 * blended; CompositingMode blending formulas). There is no depth buffer: triangles are sorted far to near
 * (painter's algorithm) between bindTarget and releaseTarget. SDL cannot do MODULATE_X2, so it is drawn as MODULATE.
 * Status: certain for the ordering rules; painter's ordering is an approximation of a depth buffer (see docs/M3G.md).
 */
#include <stdlib.h>

#include "m3g_renderer.h"

#define BATCH 192

M3GTri *m3g_queue_push(struct M3GRenderer *r)
{
    if (r->ntris == r->cap) {
        size_t ncap = r->cap ? r->cap * 2 : 1024;
        M3GTri *n = (M3GTri *)realloc(r->tris, ncap * sizeof *n);
        if (!n) {
            return NULL;
        }
        r->tris = n;
        r->cap = ncap;
    }
    r->tris[r->ntris].seq = r->seq++;
    return &r->tris[r->ntris++];
}

static int tri_order(const void *pa, const void *pb)
{
    const M3GTri *a = (const M3GTri *)pa, *b = (const M3GTri *)pb;
    if (a->layer != b->layer) return a->layer < b->layer ? -1 : 1;
    if (a->blended != b->blended) return a->blended < b->blended ? -1 : 1;
    if (a->depth != b->depth) return a->depth > b->depth ? -1 : 1;
    return a->seq < b->seq ? -1 : 1;
}

static SDL_BlendMode sdl_blend(int mode)
{
    return mode == 0 ? SDL_BLENDMODE_NONE : mode == 1 ? SDL_BLENDMODE_BLEND : mode == 2 ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_MOD;
}

static int same_state(const M3GTri *a, const M3GTri *b)
{
    return a->image == b->image && a->blend == b->blend && a->linear == b->linear && a->alpha_key == b->alpha_key;
}

static void flush(struct M3GRenderer *r, const M3GTri *state, SDL_Vertex *v, int n)
{
    SDL_Texture *tex = NULL;
    if (n == 0) {
        return;
    }
    if (state->image) {
        tex = m3g_texture_get(r, state->image, state->alpha_key, state->linear);
        if (!tex) {
            return;
        }
        SDL_SetTextureBlendMode(tex, sdl_blend(state->blend));
    } else {
        SDL_SetRenderDrawBlendMode(r->sdl, sdl_blend(state->blend));
    }
    SDL_RenderGeometry(r->sdl, tex, v, n, NULL, 0);
}

static void emit(SDL_Vertex *out, const M3GTri *t)
{
    int k;
    for (k = 0; k < 3; k++) {
        out[k].position.x = t->x[k];
        out[k].position.y = t->y[k];
        out[k].tex_coord.x = t->u[k];
        out[k].tex_coord.y = t->v[k];
        out[k].color.r = t->col[k][0];
        out[k].color.g = t->col[k][1];
        out[k].color.b = t->col[k][2];
        out[k].color.a = t->col[k][3];
    }
}

void m3g_draw_queue(struct M3GRenderer *r)
{
    SDL_Vertex verts[BATCH * 3];
    SDL_Rect old, rc;
    SDL_bool had_clip = SDL_RenderIsClipEnabled(r->sdl);
    size_t i;
    int n = 0;
    SDL_RenderGetClipRect(r->sdl, &old);
    rc.x = r->clip[0] * r->scale;
    rc.y = r->clip[1] * r->scale;
    rc.w = r->clip[2] * r->scale;
    rc.h = r->clip[3] * r->scale;
    SDL_RenderSetClipRect(r->sdl, &rc);
    if (r->ntris > 1) {
        qsort(r->tris, r->ntris, sizeof *r->tris, tri_order);
    }
    for (i = 0; i < r->ntris; i++) {
        if (n > 0 && (n == BATCH || !same_state(&r->tris[i - 1], &r->tris[i]))) {
            flush(r, &r->tris[i - 1], verts, n * 3);
            n = 0;
        }
        emit(&verts[n * 3], &r->tris[i]);
        n++;
    }
    if (n > 0) {
        flush(r, &r->tris[r->ntris - 1], verts, n * 3);
    }
    SDL_RenderSetClipRect(r->sdl, had_clip ? &old : NULL);
    r->ntris = 0;
}
