/*
 * m3gview_render.c - renders the meshes of the game and the test scene to PNG with the engine's M3G renderer.
 *
 * An SDL software renderer draws into an RGBA surface (no window needed); the pixels are written with the PNG
 * writer of the module. Also dumps the textures (original and HD) and checks the HD file naming.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "m3g_png.h"
#include "m3gview.h"

int target_open(Target *t, int scale, const char *hd_dir, int hd)
{
    memset(t, 0, sizeof *t);
    t->scale = scale;
    t->surf = SDL_CreateRGBSurfaceWithFormat(0, VIEW_W * scale, VIEW_H * scale, 32, SDL_PIXELFORMAT_ABGR8888);
    t->ren = t->surf ? SDL_CreateSoftwareRenderer(t->surf) : NULL;
    t->r = t->ren ? m3g_renderer_create(t->ren) : NULL;
    if (!t->r) {
        fprintf(stderr, "m3gview: cannot create the renderer: %s\n", SDL_GetError());
        target_close(t);
        return -1;
    }
    m3g_set_hd(t->r, hd_dir, hd);
    return 0;
}

void target_close(Target *t)
{
    m3g_renderer_destroy(t->r);
    if (t->ren) SDL_DestroyRenderer(t->ren);
    if (t->surf) SDL_FreeSurface(t->surf);
}

void target_fill(Target *t, uint8_t r, uint8_t g, uint8_t b)
{
    SDL_SetRenderDrawBlendMode(t->ren, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(t->ren, r, g, b, 255);
    SDL_RenderClear(t->ren);
}

int target_save(Target *t, const char *path)
{
    size_t n = (size_t)t->surf->w * (size_t)t->surf->h * 4;
    uint8_t *px = (uint8_t *)malloc(n);
    int rc = 1;
    if (px && SDL_RenderReadPixels(t->ren, NULL, SDL_PIXELFORMAT_ABGR8888, px, t->surf->w * 4) != 0) {
        fprintf(stderr, "m3gview: cannot read the target: %s\n", SDL_GetError());
    } else {
        rc = save_png(path, px, t->surf->w, t->surf->h);
    }
    free(px);
    return rc;
}

/* Center and radius of the bounding sphere of a mesh (decoded positions). */
static float mesh_extent(const M3GMesh *m, float c[3])
{
    float lo[3], hi[3], rad = 0.0f;
    int k;
    positions_box(m->vb, lo, hi);
    for (k = 0; k < 3; k++) {
        c[k] = 0.5f * (lo[k] + hi[k]);
        rad += 0.25f * (hi[k] - lo[k]) * (hi[k] - lo[k]);
    }
    return sqrtf(rad);
}

/* One mesh seen from an angle, with a camera that frames its bounding sphere. */
static int render_mesh(Target *t, const M3GMesh *m, const char *path)
{
    M3GCamera *cam = m3g_camera_create();
    M3GMatrix cw, mm;
    float c[3], rad = mesh_extent(m, c), dist;
    m3g_camera_set_perspective(cam, 40.0f, (float)VIEW_W / (float)VIEW_H, 10.0f, 100000.0f);
    dist = rad / sinf(20.0f * 3.14159265f / 180.0f) * 1.1f;
    scene_translation(&cw, 0.0f, 0.0f, dist);
    m3g_mat_identity(&mm);
    m3g_mat_post_rotate(&mm, -20.0f, 1.0f, 0.0f, 0.0f);
    m3g_mat_post_rotate(&mm, 30.0f, 0.0f, 1.0f, 0.0f);
    m3g_mat_post_translate(&mm, -c[0], -c[1], -c[2]);
    target_fill(t, 96, 120, 150);
    m3g_bind_target(t->r, 0, 0, VIEW_W, VIEW_H, t->scale);
    m3g_set_camera(t->r, cam, &cw);
    m3g_render(t->r, &m->n, &mm);
    m3g_release_target(t->r);
    m3g_camera_free(cam);
    return target_save(t, path);
}

#define SHEET_COLS 5
#define SHEET_CELL_W (VIEW_W / 2)
#define SHEET_CELL_H (VIEW_H / 2)

/* Adds a 240x320 RGBA image, reduced to half size with a 2x2 box filter, as cell `idx` of the contact sheet. */
static void sheet_add(uint8_t *sheet, int rows, int idx, const uint8_t *img)
{
    int cx = idx % SHEET_COLS, cy = idx / SHEET_COLS, x, y, k;
    int sw = SHEET_COLS * SHEET_CELL_W;
    if (cy >= rows) return;
    for (y = 0; y < SHEET_CELL_H; y++) {
        for (x = 0; x < SHEET_CELL_W; x++) {
            for (k = 0; k < 4; k++) {
                int s = img[((2 * y) * VIEW_W + 2 * x) * 4 + k] + img[((2 * y) * VIEW_W + 2 * x + 1) * 4 + k] +
                        img[((2 * y + 1) * VIEW_W + 2 * x) * 4 + k] + img[((2 * y + 1) * VIEW_W + 2 * x + 1) * 4 + k];
                sheet[((size_t)(cy * SHEET_CELL_H + y) * (size_t)sw + (size_t)(cx * SHEET_CELL_W + x)) * 4 + (size_t)k] = (uint8_t)(s / 4);
            }
        }
    }
}

/* SDL without a window and the two targets of render_all: original size, and `scale` with HD textures. 0 or -1. */
static int render_open(Target *t1, Target *t2, int scale, const char *hd_dir)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "m3gview: SDL_Init: %s\n", SDL_GetError());
        return -1;
    }
    if (target_open(t1, 1, NULL, 0) == 0) {
        if (target_open(t2, scale, hd_dir, 1) == 0) return 0;
        target_close(t1);
    }
    SDL_Quit();
    return -1;
}

int render_all(M3GFile *f, const char *outdir, const char *hd_dir, int scale)
{
    Target t1, t2;
    char path[1200];
    int i, rc = 0, rows = (kGameMeshIdCount + SHEET_COLS - 1) / SHEET_COLS, sw = SHEET_COLS * SHEET_CELL_W;
    M3GObject *world = f->roots[f->nroots - 1];
    uint8_t *sheet = (uint8_t *)calloc((size_t)sw * (size_t)(rows * SHEET_CELL_H) * 4, 1);
    if (render_open(&t1, &t2, scale, hd_dir) != 0) {
        free(sheet);
        return 1;
    }
    for (i = 0; i < kGameMeshIdCount; i++) {
        M3GMesh *m = (M3GMesh *)m3g_find(world, (uint32_t)kGameMeshIds[i]);
        int w, h;
        uint8_t *img;
        if (!m || m->n.o.type != M3G_T_MESH) {
            fprintf(stderr, "m3gview: mesh %d not found\n", kGameMeshIds[i]);
            rc = 1;
            continue;
        }
        scene_prepare_game_mesh(m);
        snprintf(path, sizeof path, "%s/mesh_%02d.png", outdir, kGameMeshIds[i]);
        rc |= render_mesh(&t1, m, path);
        if (sheet && (img = m3g_png_load_file(path, &w, &h)) != NULL) {
            sheet_add(sheet, rows, i, img);
            free(img);
        }
        snprintf(path, sizeof path, "%s/mesh_%02d_hd.png", outdir, kGameMeshIds[i]);
        rc |= render_mesh(&t2, m, path);
    }
    snprintf(path, sizeof path, "%s/meshes_sheet.png", outdir);
    rc |= save_png(path, sheet, sw, rows * SHEET_CELL_H);
    free(sheet);
    target_close(&t1);
    target_close(&t2);
    SDL_Quit();
    return rc;
}

/* Writes every texture (original and HD) and checks the HD files against our own Scale2x. */
int dump_textures(const M3GFile *f, const char *outdir, const char *hd_dir)
{
    uint32_t i;
    int rc = 0;
    char path[1200];
    for (i = 1; i <= f->count; i++) {
        const M3GImage2D *im = (const M3GImage2D *)f->objs[i];
        int w = 0, h = 0, w2 = 0, h2 = 0, from_file = 0, scratch = 0;
        uint8_t *calc, *file;
        if (im->o.type != M3G_T_IMAGE2D) continue;
        snprintf(path, sizeof path, "%s/tex_%03u_%dx%d.png", outdir, i, im->width, im->height);
        rc |= save_png(path, im->rgba, im->width, im->height);
        calc = m3g_image_hd_pixels(im, NULL, 2, &w, &h, &scratch);
        file = m3g_image_hd_pixels(im, hd_dir, 2, &w2, &h2, &from_file);
        printf("#%-3u %dx%d palette-free rgba: HD file %s", i, im->width, im->height, from_file ? "found" : "missing");
        if (from_file && calc) printf(", Scale2x of the original %s the file", memcmp(calc, file, (size_t)w * (size_t)h * 4) ? "DIFFERS from" : "equals");
        printf("\n");
        snprintf(path, sizeof path, "%s/tex_%03u_%dx%d_hd.png", outdir, i, im->width, im->height);
        rc |= save_png(path, file, w2, h2);
        free(calc);
        free(file);
    }
    return rc;
}
