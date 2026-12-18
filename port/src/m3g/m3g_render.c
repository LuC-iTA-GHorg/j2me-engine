/*
 * m3g_render.c - renderer state: bind/release target, viewport, camera, clear (javax.microedition.m3g.Graphics3D).
 *
 * Source: JSR-184 v1.1 javadoc, Graphics3D (bindTarget, releaseTarget, setViewport, setCamera, clear).
 * Status: certain for the covered behavior; depth buffer, antialiasing, dithering and lights are not implemented.
 */
#include <stdlib.h>
#include <string.h>

#include "m3g_renderer.h"

M3GRenderer *m3g_renderer_create(SDL_Renderer *sdl)
{
    M3GRenderer *r = (M3GRenderer *)calloc(1, sizeof *r);
    if (r) {
        r->sdl = sdl;
        r->scale = 1;
        m3g_mat_identity(&r->proj);
        m3g_mat_identity(&r->view);
    }
    return r;
}

void m3g_renderer_destroy(M3GRenderer *r)
{
    if (r) {
        free(r->tris);
        free(r->hd_dir);
        free(r);
    }
}

void m3g_set_hd(M3GRenderer *r, const char *dir, int enable)
{
    free(r->hd_dir);
    r->hd_dir = NULL;
    if (dir && dir[0]) {
        size_t n = strlen(dir) + 1;
        r->hd_dir = (char *)malloc(n);
        if (r->hd_dir) {
            memcpy(r->hd_dir, dir, n);
        }
    }
    r->hd_enable = enable;
}

int m3g_bind_target(M3GRenderer *r, int x, int y, int w, int h, int scale)
{
    if (r->bound) {
        return -1;
    }
    r->bound = 1;
    r->scale = scale < 1 ? 1 : scale;
    r->clip[0] = r->vp[0] = x;
    r->clip[1] = r->vp[1] = y;
    r->clip[2] = r->vp[2] = w;
    r->clip[3] = r->vp[3] = h;
    r->ntris = 0;
    return 0;
}

void m3g_set_viewport(M3GRenderer *r, int x, int y, int w, int h)
{
    r->vp[0] = x;
    r->vp[1] = y;
    r->vp[2] = w;
    r->vp[3] = h;
}

void m3g_set_camera(M3GRenderer *r, const M3GCamera *cam, const M3GMatrix *cam_to_world)
{
    r->cam = cam;
    r->have_camera = 0;
    if (!cam) {
        return;
    }
    if (cam_to_world) {
        r->view = *cam_to_world;
    } else {
        m3g_mat_identity(&r->view);
    }
    r->have_camera = m3g_mat_invert(&r->view);      /* the view matrix is the inverse of camera-to-world */
}

void m3g_clear(M3GRenderer *r, const M3GBackground *bg)
{
    SDL_Rect rc, old;
    SDL_bool had_clip = SDL_RenderIsClipEnabled(r->sdl);
    uint8_t c[4] = {0, 0, 0, 0};
    if (bg && !bg->color_clear) {
        return;                     /* only the depth buffer would be cleared: there is none */
    }
    if (bg) {
        memcpy(c, bg->color, 4);
    }
    rc.x = r->vp[0] * r->scale;
    rc.y = r->vp[1] * r->scale;
    rc.w = r->vp[2] * r->scale;
    rc.h = r->vp[3] * r->scale;
    SDL_RenderGetClipRect(r->sdl, &old);
    SDL_Rect clip = {r->clip[0] * r->scale, r->clip[1] * r->scale, r->clip[2] * r->scale, r->clip[3] * r->scale};
    SDL_RenderSetClipRect(r->sdl, &clip);
    SDL_SetRenderDrawBlendMode(r->sdl, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r->sdl, c[0], c[1], c[2], c[3]);
    SDL_RenderFillRect(r->sdl, &rc);
    SDL_RenderSetClipRect(r->sdl, had_clip ? &old : NULL);
}

void m3g_release_target(M3GRenderer *r)
{
    if (r->bound) {
        m3g_draw_queue(r);
        r->bound = 0;
    }
}
