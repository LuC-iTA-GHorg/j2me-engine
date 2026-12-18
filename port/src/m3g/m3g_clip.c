/*
 * m3g_clip.c - polygon clipping against the clip volume.
 *
 * Source: JSR-184 v1.1 javadoc (Camera, Graphics3D: clipping volume -w <= x,y,z <= w, parts with negative w are
 * discarded; follows OpenGL 1.3 section 2.11). Sutherland-Hodgman, attributes are interpolated linearly in clip
 * space (so texture coordinates are interpolated linearly in screen space, as the specification allows).
 * Status: certain.
 */
#include <string.h>

#include "m3g_renderer.h"

/* Signed distance of a vertex to plane k (0..5): x >= -w, x <= w, y >= -w, y <= w, z >= -w, z <= w. */
static float plane_dist(const M3GVert *v, int k)
{
    float c = v->clip[k >> 1];
    return (k & 1) ? v->clip[3] - c : v->clip[3] + c;
}

static M3GVert lerp_vert(const M3GVert *a, const M3GVert *b, float t)
{
    M3GVert r;
    int i;
    for (i = 0; i < 4; i++) {
        r.clip[i] = a->clip[i] + (b->clip[i] - a->clip[i]) * t;
        r.col[i] = a->col[i] + (b->col[i] - a->col[i]) * t;
    }
    r.u = a->u + (b->u - a->u) * t;
    r.v = a->v + (b->v - a->v) * t;
    return r;
}

static int clip_plane(const M3GVert *in, int n, M3GVert *out, int k)
{
    int i, m = 0;
    for (i = 0; i < n; i++) {
        const M3GVert *a = &in[i], *b = &in[(i + 1) % n];
        float da = plane_dist(a, k), db = plane_dist(b, k);
        if (da >= 0.0f && m < M3G_POLY_MAX) {
            out[m++] = *a;
        }
        /* Always from the inside vertex to the outside one: two triangles that share this edge walk it in opposite
         * directions, and must get the very same point, or a crack opens between them on the screen. */
        if ((da >= 0.0f) != (db >= 0.0f) && m < M3G_POLY_MAX) {
            out[m++] = da >= 0.0f ? lerp_vert(a, b, da / (da - db)) : lerp_vert(b, a, db / (db - da));
        }
    }
    return m;
}

int m3g_clip_polygon(const M3GVert *in, int n, M3GVert *out)
{
    M3GVert tmp[M3G_POLY_MAX];
    int k;
    memcpy(out, in, (size_t)n * sizeof *in);
    for (k = 0; k < 6 && n >= 3; k++) {
        memcpy(tmp, out, (size_t)n * sizeof *out);
        n = clip_plane(tmp, n, out, k);
    }
    return n >= 3 ? n : 0;
}
