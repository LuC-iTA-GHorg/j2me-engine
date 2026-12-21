/*
 * m3g.h - public C API of the M3G (JSR-184) module of the engine.
 *
 * What:   loads M3G files and renders their meshes in software on top of SDL2 (SDL_RenderGeometry).
 * Source: JSR-184 v1.1 specification. The API is independent of the Java runtime: the Java classes of
 *         javax.microedition.m3g bind to these functions (see docs/M3G.md for the mapping).
 * Status: see docs/M3G.md for what is supported.
 *
 * Coordinates given to the renderer are logical device pixels (for example 240x320); the `scale` argument of
 * m3g_bind_target says how many physical pixels the target has per logical pixel (1, or 2 for the HD target).
 */
#ifndef M3G_H
#define M3G_H

#include "m3g_types.h"

struct SDL_Renderer;

/* ---- loading (javax.microedition.m3g.Loader) ---- */

/* Loads a file from memory. Returns 0 and sets *out, or -1 with a message in err. Free with m3g_file_free. */
int m3g_load(const uint8_t *data, size_t size, M3GFile **out, char *err, size_t errsz);
void m3g_file_free(M3GFile *f);
/* Object3D.find: the first object reachable from root whose user id matches, or NULL. */
M3GObject *m3g_find(M3GObject *root, uint32_t user_id);
const char *m3g_type_name(int type);

/* ---- scene graph helpers ---- */

/* Composite transform T R S M of a Transformable (Node.getTransform / Transformable.getCompositeTransform). */
void m3g_xform_composite(const M3GXform *xf, M3GMatrix *out);
/* Projection matrix of a camera (Camera.getProjection(Transform)). Returns 0 if near == far. */
int m3g_camera_projection(const M3GCamera *cam, M3GMatrix *out);
/* A new camera owned by the caller (free with m3g_camera_free): generic projection, identity matrix. */
M3GCamera *m3g_camera_create(void);
void m3g_camera_free(M3GCamera *cam);
void m3g_camera_set_perspective(M3GCamera *cam, float fovy_deg, float aspect, float near_d, float far_d);
/* A new Background owned by the caller (Background()): transparent black, no image, BORDER modes, both clears on. */
M3GBackground *m3g_background_create(void);
void m3g_background_free(M3GBackground *bg);
/* A new CompositingMode owned by the caller (CompositingMode()): REPLACE blending, alpha threshold 0, depth test, depth,
 * colour and alpha write on, no depth offset (JSR-184 defaults). */
M3GCompositing *m3g_compositing_create(void);
void m3g_compositing_free(M3GCompositing *m);
/* Image2D(format, width, height): a new image owned by the caller, every pixel opaque white (free with m3g_image_free,
 * which also drops its renderer cache). NULL if memory runs out. */
M3GImage2D *m3g_image_create(int format, int width, int height);
void m3g_image_free(M3GImage2D *im);
/* Texture2D(image): a new texture owned by the caller (the image is not), with the defaults of the API: FUNC_MODULATE,
 * WRAP_REPEAT in both directions, FILTER_BASE_LEVEL and FILTER_NEAREST, black blend colour, identity transform. */
M3GTexture2D *m3g_texture_create(M3GImage2D *image);
void m3g_texture_free(M3GTexture2D *t);

/* Setters used by the game on loaded objects (Appearance.setMaterial / setCompositingMode, Texture2D.setBlending / setWrapping). */
void m3g_appearance_set_material(M3GAppearance *a, M3GMaterial *m);
void m3g_appearance_set_compositing(M3GAppearance *a, M3GCompositing *m);
void m3g_texture_set_blending(M3GTexture2D *t, int func);
void m3g_texture_set_wrapping(M3GTexture2D *t, int wrap_s, int wrap_t);

/* ---- rendering (javax.microedition.m3g.Graphics3D) ---- */

typedef struct M3GRenderer M3GRenderer;

M3GRenderer *m3g_renderer_create(struct SDL_Renderer *sdl);
void m3g_renderer_destroy(M3GRenderer *r);
/* HD textures: `dir` holds files tex_NNN_WxH_scale2x.png (NNN = object index in the M3G file, WxH of the original);
 * textures without a file are enlarged with Scale2x at run time. Used only when the bound target has scale >= 2.
 * dir may be NULL (run-time Scale2x only). enable = 0 turns the HD textures off. */
void m3g_set_hd(M3GRenderer *r, const char *dir, int enable);
/* Graphics3D.bindTarget: the target is the SDL render target of `sdl`; (x, y, w, h) is the current clip rectangle of
 * the 2D Graphics in logical pixels and becomes the viewport; the clip rectangle is respected. Returns -1 if a
 * target is already bound. */
int m3g_bind_target(M3GRenderer *r, int x, int y, int w, int h, int scale);
void m3g_set_viewport(M3GRenderer *r, int x, int y, int w, int h);
/* Graphics3D.setCamera: cam_to_world may be NULL (identity). The matrix is copied. */
void m3g_set_camera(M3GRenderer *r, const M3GCamera *cam, const M3GMatrix *cam_to_world);
/* Graphics3D.clear(Background): bg may be NULL (clears to transparent black). */
void m3g_clear(M3GRenderer *r, const M3GBackground *bg);
/* Graphics3D.render(Node, Transform): the node's own transformation is ignored, `to_world` replaces it
 * (NULL = identity). Triangles are queued and drawn, depth sorted, by m3g_release_target. Returns -1 on error. */
int m3g_render(M3GRenderer *r, const M3GNode *node, const M3GMatrix *to_world);
void m3g_release_target(M3GRenderer *r);

/* Scale2x enlargement of an RGBA image (AdvMAME2x): out must hold (2w)*(2h)*4 bytes. */
void m3g_scale2x(const uint8_t *rgba, int w, int h, uint8_t *out);
/* Scale2x applied until the image is `factor` times larger (1, 2 or 4; 4 is Scale4x); malloc'd, NULL if out of memory. */
uint8_t *m3g_scale_times(const uint8_t *rgba, int w, int h, int factor);

/* HD pixels of a texture, `factor` (2 or 4) times the original, RGBA, malloc'd: the 2x file of `dir` when it exists,
 * else the original, enlarged with Scale2x up to `factor`. *from_file tells which. Used by the renderer and by
 * tools/m3gview to check the HD file naming. */
uint8_t *m3g_image_hd_pixels(const M3GImage2D *im, const char *dir, int factor, int *w, int *h, int *from_file);

#endif
