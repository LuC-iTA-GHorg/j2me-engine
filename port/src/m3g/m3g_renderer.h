/*
 * m3g_renderer.h - internal declarations shared by the renderer modules (not part of the public API).
 */
#ifndef M3G_RENDERER_H
#define M3G_RENDERER_H

#include <SDL.h>

#include "m3g.h"

/* A vertex on its way through the pipeline: clip coordinates, texture coordinates, color 0..1. */
typedef struct M3GVert {
    float clip[4];
    float u, v;
    float col[4];
} M3GVert;

/* A screen-space triangle waiting for release_target. */
typedef struct M3GTri {
    float x[3], y[3], u[3], v[3];
    uint8_t col[3][4];
    float depth;                /* mean normalized device z: smaller is nearer */
    int16_t layer;
    uint8_t blended;            /* 0 = REPLACE (drawn first inside a layer) */
    uint8_t blend;              /* SDL blend mode index: see m3g_draw.c */
    uint8_t linear;
    uint16_t alpha_key;         /* texture alpha threshold key (threshold, bit 8 = binary alpha) */
    M3GImage2D *image;          /* NULL = untextured */
    uint32_t seq;
} M3GTri;

struct M3GRenderer {
    SDL_Renderer *sdl;
    int bound, scale;
    int clip[4], vp[4];         /* logical pixels */
    const M3GCamera *cam;
    M3GMatrix proj, view, pv;
    int have_camera;
    M3GTri *tris;
    size_t ntris, cap;
    uint32_t seq;
    char *hd_dir;
    int hd_enable;
};

#define M3G_POLY_MAX 16

/* SDL_RenderGeometry floors the vertex coordinates; the pixel-center rule of the specification rounds them to the
 * nearest pixel corner. Adding half a pixel turns the floor into that rounding (checked with a probe quad). */
#define M3G_SDL_BIAS 0.5f

/* Clips a convex polygon against the six planes of the clip volume (-w <= x,y,z <= w); returns the vertex count. */
int m3g_clip_polygon(const M3GVert *in, int n, M3GVert *out);
M3GTri *m3g_queue_push(struct M3GRenderer *r);
/* Sorts and draws the queued triangles, then empties the queue. */
void m3g_draw_queue(struct M3GRenderer *r);
/* Texture of an image for the current target: alpha_key = threshold | 0x100 when REPLACE makes alpha binary. */
SDL_Texture *m3g_texture_get(struct M3GRenderer *r, M3GImage2D *im, int alpha_key, int linear);

#endif
