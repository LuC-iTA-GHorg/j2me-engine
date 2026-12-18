/*
 * m3gb_graphics3d.c - javax.microedition.m3g.Graphics3D and Loader on the M3G module.
 *
 * bindTarget(Graphics) draws straight into the LcdSurface of the Graphics (the screen or a mutable image): the
 * surface is wrapped in an SDL surface and an SDL software renderer, kept while the same surface is bound again;
 * the clip of the Graphics (translation applied) becomes the viewport and the clip of the 3D frame (docs/LCDUI.md,
 * section 8). Textures live in the SDL renderer, so a new renderer first drops the texture caches of every loaded
 * file. Loader.load reads the resource from the JAR and returns the root-level objects of the file.
 * Source: JSR-184 API, Graphics3D and Loader. Reliability: certain for the calls the game makes; Image2D targets,
 * lights and setViewport are not provided (docs/M3G.md).
 */
#include "m3gbind.h"
#include "lcdui.h"

#include <SDL.h>
#include <stdlib.h>

#define M(n, d, f) {n, d, (RtFn)f}
#define G3D(o) ((struct javax_microedition_m3g_Graphics3D *)(o))

static struct {
	M3GRenderer *r;
	SDL_Renderer *sdl;
	SDL_Surface *surf;
	const uint32_t *px;   /* pixels of the wrapped LcdSurface */
	int w, h, scale;
	int bound;
	const M3GCamera *cam; /* camera of setCamera and its camera-to-world matrix */
	M3GMatrix cam_to_world;
} g3;

static jref the_g3d;

static void drop_texture(M3GImage2D *im)
{
	if (im->gpu && im->gpu_free)
		im->gpu_free(im->gpu);
	im->gpu = NULL;
	im->gpu_free = NULL;
}

static void close_target(void)
{
	m3gb_each_image(drop_texture); /* SDL frees the textures of a renderer with it: no cache may keep them */
	m3g_renderer_destroy(g3.r);
	if (g3.sdl)
		SDL_DestroyRenderer(g3.sdl);
	if (g3.surf)
		SDL_FreeSurface(g3.surf);
	g3.r = NULL, g3.sdl = NULL, g3.surf = NULL, g3.px = NULL;
}

/* A renderer drawing into the pixels of s; 0, or -1 with a pending exception. */
static int open_target(const LcdSurface *s)
{
	if (g3.r && g3.px == s->px && g3.w == s->w && g3.h == s->h && g3.scale == s->scale)
		return 0;
	close_target();
	int pw = s->w * s->scale, ph = s->h * s->scale;
	g3.surf = SDL_CreateRGBSurfaceWithFormatFrom(s->px, pw, ph, 32, pw * 4, SDL_PIXELFORMAT_ARGB8888);
	g3.sdl = g3.surf ? SDL_CreateSoftwareRenderer(g3.surf) : NULL;
	g3.r = g3.sdl ? m3g_renderer_create(g3.sdl) : NULL;
	if (!g3.r) {
		close_target();
		rt_throw_new(&java_lang_IllegalArgumentException__class, "no 3D renderer for this target");
		return -1;
	}
	m3g_set_hd(g3.r, lcd_cfg.hd_dir, lcd_cfg.scale2x);
	g3.px = s->px, g3.w = s->w, g3.h = s->h, g3.scale = s->scale;
	return 0;
}

jref javax_microedition_m3g_Graphics3D_getInstance__(void)
{
	if (!the_g3d) {
		rt_root_add(&the_g3d);
		the_g3d = rt_new(&javax_microedition_m3g_Graphics3D__class);
	}
	return the_g3d;
}

static int need_bound(void)
{
	if (g3.bound)
		return 1;
	rt_throw_new(&java_lang_IllegalStateException__class, "no target bound");
	return 0;
}

static void g3d_bind(jref self, jref target, jint depth, jint hints)
{
	(void)depth, (void)hints; /* no depth buffer (triangles are sorted) and no rendering hints */
	if (g3.bound) {
		rt_throw_new(&java_lang_IllegalStateException__class, "a target is already bound");
		return;
	}
	if (rt_nchk(target))
		return;
	if (!rt_instanceof(target, &javax_microedition_lcdui_Graphics__class)) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "target is not a Graphics");
		return;
	}
	LcdClip c;
	lcd_graphics_clip(target, &c);
	if (open_target(LCD_GR(target)->target) != 0)
		return;
	int w = c.x1 > c.x0 ? c.x1 - c.x0 : 0, h = c.y1 > c.y0 ? c.y1 - c.y0 : 0;
	m3g_bind_target(g3.r, c.x0, c.y0, w, h, g3.scale);
	m3g_set_camera(g3.r, g3.cam, &g3.cam_to_world);
	g3.bound = 1;
	G3D(self)->target = target;
}

static void g3d_release(jref self)
{
	if (!g3.bound)
		return;
	m3g_release_target(g3.r);
	g3.bound = 0;
	G3D(self)->target = NULL;
}

static void g3d_reset_lights(jref self) { (void)self; /* lights are not provided: there is nothing to remove */ }

static void g3d_clear(jref self, jref bg)
{
	(void)self;
	const M3GBackground *b = NULL;
	if (!need_bound() || (bg && !(b = (const M3GBackground *)m3gb_native(bg, M3G_T_BACKGROUND))))
		return;
	m3g_clear(g3.r, b);
}

static void g3d_camera(jref self, jref cam, jref t)
{
	G3D(self)->camera = cam;
	g3.cam = cam ? (const M3GCamera *)m3gb_native(cam, M3G_T_CAMERA) : NULL;
	if (t)
		g3.cam_to_world = *M3GB_MAT(t);
	else
		m3g_mat_identity(&g3.cam_to_world);
	if (g3.bound)
		m3g_set_camera(g3.r, g3.cam, &g3.cam_to_world);
}

static int is_renderable(const M3GObject *o)
{
	return o->type == M3G_T_MESH || o->type == M3G_T_GROUP || o->type == M3G_T_WORLD || o->type == M3G_T_SPRITE ||
		o->type == M3G_T_MORPHING || o->type == M3G_T_SKINNED;
}

static void g3d_render(jref self, jref node, jref t)
{
	(void)self;
	if (rt_nchk(node) || !need_bound())
		return;
	M3GObject *n = M3GB_NATIVE(node);
	if (!n || !is_renderable(n)) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "node is not a Mesh, Sprite3D or Group");
		return;
	}
	if (!g3.cam) {
		rt_throw_new(&java_lang_IllegalStateException__class, "no camera");
		return;
	}
	m3g_render(g3.r, (const M3GNode *)n, t ? M3GB_MAT(t) : NULL);
}

static const RtMethod g3d_methods[] = {
	M("bindTarget", "(Ljava/lang/Object;ZI)V", g3d_bind), M("releaseTarget", "()V", g3d_release),
	M("resetLights", "()V", g3d_reset_lights), M("clear", "(Ljavax/microedition/m3g/Background;)V", g3d_clear),
	M("render", "(Ljavax/microedition/m3g/Node;Ljavax/microedition/m3g/Transform;)V", g3d_render),
	M("setCamera", "(Ljavax/microedition/m3g/Camera;Ljavax/microedition/m3g/Transform;)V", g3d_camera),
};
static const uint16_t g3d_refs[] = {
	offsetof(struct javax_microedition_m3g_Graphics3D, target), offsetof(struct javax_microedition_m3g_Graphics3D, camera)};
RtClass javax_microedition_m3g_Graphics3D__class = {.name = "javax/microedition/m3g/Graphics3D", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC, .size = sizeof(struct javax_microedition_m3g_Graphics3D), .refs = g3d_refs, .nrefs = 2,
	.methods = g3d_methods, .nmethods = sizeof(g3d_methods) / sizeof(g3d_methods[0]), .init_state = RT_INIT_DONE};

/* ---------------------------------------------------------------- Loader */

/* Object3D[] with the root-level objects of the file (those no other object references). */
static jref roots_array(M3GFile *file)
{
	RT_NATIVE_FRAME(F, r, 2, "Loader.load");
	r[0] = m3gb_file_holder(file);
	if (r[0])
		r[1] = rt_new_array(rt_array_of(&javax_microedition_m3g_Object3D__class), (jint)file->nroots);
	for (uint32_t i = 0; r[1] && i < file->nroots; i++) {
		jref w = m3gb_wrap(r[0], file->roots[i]);
		RT_ADATA(r[1], jref)[i] = w;
	}
	rt_leave(&F);
	return r[1];
}

jref javax_microedition_m3g_Loader_load__Ljava_lang_String_2(jref name)
{
	if (rt_nchk(name))
		return NULL;
	char *n = rt_string_to_utf8(name);
	size_t size = 0;
	uint8_t *data = rt_resource_bytes(n, &size);
	free(n);
	if (!data) {
		rt_throw_new(&java_io_IOException__class, "M3G resource not found");
		return NULL;
	}
	M3GFile *file = NULL;
	char err[160];
	int rc = m3g_load(data, size, &file, err, sizeof err);
	free(data);
	if (rc != 0) {
		rt_throw_new(&java_io_IOException__class, err);
		return NULL;
	}
	return roots_array(file);
}

RtClass javax_microedition_m3g_Loader__class = {.name = "javax/microedition/m3g/Loader", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
