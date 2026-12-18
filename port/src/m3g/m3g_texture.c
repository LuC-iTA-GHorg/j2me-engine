/*
 * m3g_texture.c - Image2D to SDL texture, with the optional HD (2x) replacement.
 *
 * HD source: a file tex_NNN_WxH_scale2x.png of the user's HD folder (NNN = index of the Image2D object in the M3G
 * file, WxH = size of the original; checked on the target game: the names match the object indices #3..#19);
 * without a file the image is enlarged with Scale2x. The alpha threshold of CompositingMode has no SDL
 * counterpart, so it is baked into the texture alpha (fragments below the threshold become fully transparent).
 * Status: certain (HD index mapping verified by tools/m3gview "textures").
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m3g_png.h"
#include "m3g_renderer.h"

typedef struct TexCache {
    SDL_Texture *tex;
    int key, linear, hd;
} TexCache;

static void cache_free(void *p)
{
    TexCache *c = (TexCache *)p;
    if (c->tex) {
        SDL_DestroyTexture(c->tex);
    }
    free(c);
}

uint8_t *m3g_image_hd_pixels(const M3GImage2D *im, const char *dir, int *w, int *h, int *from_file)
{
    char path[1100];
    int fw = 0, fh = 0;
    uint8_t *px = NULL, *out;
    if (dir && dir[0]) {
        snprintf(path, sizeof path, "%s/tex_%03u_%dx%d_scale2x.png", dir, im->o.index, im->width, im->height);
        px = m3g_png_load_file(path, &fw, &fh);
        if (px && fw == im->width * 2 && fh == im->height * 2) {
            *w = fw;
            *h = fh;
            *from_file = 1;
            return px;
        }
        free(px);
    }
    out = (uint8_t *)malloc((size_t)im->width * (size_t)im->height * 16);
    if (out) {
        m3g_scale2x(im->rgba, im->width, im->height, out);
        *w = im->width * 2;
        *h = im->height * 2;
        *from_file = 0;
    }
    return out;
}

static void apply_alpha_key(uint8_t *px, size_t count, int key)
{
    int thr = key & 0xFF, binary = (key & 0x100) != 0;
    size_t i;
    for (i = 0; i < count; i++) {
        uint8_t *a = px + i * 4 + 3;
        if (*a < thr) {
            *a = 0;
        } else if (binary) {
            *a = 255;
        }
    }
}

SDL_Texture *m3g_texture_get(struct M3GRenderer *r, M3GImage2D *im, int alpha_key, int linear)
{
    TexCache *c = (TexCache *)im->gpu;
    int hd = r->hd_enable && r->scale >= 2, w = im->width, h = im->height, from_file = 0;
    uint8_t *px;
    if (c && c->tex && c->key == alpha_key && c->linear == linear && c->hd == hd) {
        return c->tex;
    }
    if (!c) {
        c = (TexCache *)calloc(1, sizeof *c);
        if (!c) {
            return NULL;
        }
        im->gpu = c;
        im->gpu_free = cache_free;
    }
    if (c->tex) {
        SDL_DestroyTexture(c->tex);
        c->tex = NULL;
    }
    px = hd ? m3g_image_hd_pixels(im, r->hd_dir, &w, &h, &from_file) : (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    if (!px) {
        return NULL;
    }
    if (!hd) {
        memcpy(px, im->rgba, (size_t)w * (size_t)h * 4);
    }
    apply_alpha_key(px, (size_t)w * (size_t)h, alpha_key);
    c->tex = SDL_CreateTexture(r->sdl, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (c->tex) {
        SDL_UpdateTexture(c->tex, NULL, px, w * 4);
        SDL_SetTextureScaleMode(c->tex, linear ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    }
    free(px);
    c->key = alpha_key;
    c->linear = linear;
    c->hd = hd;
    return c->tex;
}
