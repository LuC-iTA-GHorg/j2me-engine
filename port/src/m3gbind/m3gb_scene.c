/*
 * m3gb_scene.c - methods of Object3D, Mesh, Appearance, Texture2D, Camera and Background, and the constructors of
 * Camera, Background, Image2D(format, width, height) and Texture2D(Image2D), on the objects of the M3G module.
 * Source: JSR-184 API (method contracts, constant values: Camera.GENERIC 48, PARALLEL 49, PERSPECTIVE 50; Texture2D
 * FUNC_ADD..FUNC_REPLACE 224..228, WRAP_CLAMP 240, WRAP_REPEAT 241; Image2D ALPHA..RGBA 96..100; IllegalArgumentException
 * for an invalid format or size, and for a texture image whose sides are not powers of two up to maxTextureDimension).
 * Reliability: certain for what the methods do, except maxTextureDimension: 256, the minimum the specification allows
 * (own choice); see docs/M3G.md for the parts of the API that are not provided.
 */
#include "m3gbind.h"

#define M(n, d, f) {n, d, (RtFn)f}
#define IAE(msg) rt_throw_new(&java_lang_IllegalArgumentException__class, msg)

/* ---------------------------------------------------------------- Object3D */

static jref o3d_find(jref self, jint user_id)
{
	return m3gb_wrap_from(self, m3g_find(M3GB_NATIVE(self), (uint32_t)user_id));
}

static jint o3d_user_id(jref self) { return (jint)M3GB_NATIVE(self)->user_id; }

const RtMethod m3gb_object3d_methods[] = {
	M("find", "(I)Ljavax/microedition/m3g/Object3D;", o3d_find), M("getUserID", "()I", o3d_user_id),
};
_Static_assert(sizeof(m3gb_object3d_methods) / sizeof(m3gb_object3d_methods[0]) == M3GB_N_OBJECT3D, "method count");

/* ---------------------------------------------------------------- Mesh */

/* MorphingMesh and SkinnedMesh are read but not decoded by the module (docs/M3G.md): they have no submeshes here. */
static M3GMesh *mesh_of(jref self) { return (M3GMesh *)m3gb_native(self, M3G_T_MESH); }

static jint mesh_submeshes(jref self)
{
	M3GMesh *m = mesh_of(self);
	return m ? (jint)m->nsub : 0;
}

static jref mesh_appearance(jref self, jint i)
{
	M3GMesh *m = mesh_of(self);
	if (!m || i < 0 || (uint32_t)i >= m->nsub) {
		rt_throw_new(&java_lang_IndexOutOfBoundsException__class, "submesh index");
		return NULL;
	}
	return m3gb_wrap_from(self, (M3GObject *)m->sub[i].appearance);
}

const RtMethod m3gb_mesh_methods[] = {
	M("getSubmeshCount", "()I", mesh_submeshes), M("getAppearance", "(I)Ljavax/microedition/m3g/Appearance;", mesh_appearance),
};
_Static_assert(sizeof(m3gb_mesh_methods) / sizeof(m3gb_mesh_methods[0]) == M3GB_N_MESH, "method count");

/* ---------------------------------------------------------------- Appearance */

static jref app_texture(jref self, jint unit)
{
	M3GAppearance *a = (M3GAppearance *)M3GB_NATIVE(self);
	if (unit < 0 || unit >= M3G_MAX_TEXCOORDS) {
		rt_throw_new(&java_lang_IndexOutOfBoundsException__class, "texture unit");
		return NULL;
	}
	return (uint32_t)unit < a->ntex ? m3gb_wrap_from(self, (M3GObject *)a->tex[unit]) : NULL;
}

static void app_material(jref self, jref material)
{
	M3GMaterial *m = NULL;
	if (material && !(m = (M3GMaterial *)m3gb_native(material, M3G_T_MATERIAL)))
		return;
	m3g_appearance_set_material((M3GAppearance *)M3GB_NATIVE(self), m);
	M3GB_OBJ(self)->link = material; /* the native pointer stays valid while the Java object lives */
}

const RtMethod m3gb_appearance_methods[] = {
	M("getTexture", "(I)Ljavax/microedition/m3g/Texture2D;", app_texture),
	M("setMaterial", "(Ljavax/microedition/m3g/Material;)V", app_material),
	M("getCompositingMode", "()Ljavax/microedition/m3g/CompositingMode;", m3gb_app_get_compositing),
	M("setCompositingMode", "(Ljavax/microedition/m3g/CompositingMode;)V", m3gb_app_set_compositing),
};
_Static_assert(sizeof(m3gb_appearance_methods) / sizeof(m3gb_appearance_methods[0]) == M3GB_N_APPEARANCE, "method count");

/* ---------------------------------------------------------------- Texture2D */

static void tex_blending(jref self, jint func)
{
	if (func < M3G_FUNC_ADD || func > M3G_FUNC_REPLACE) {
		IAE("blending function");
		return;
	}
	m3g_texture_set_blending((M3GTexture2D *)M3GB_NATIVE(self), func);
}

static void tex_wrapping(jref self, jint s, jint t)
{
	if ((s != M3G_WRAP_CLAMP && s != M3G_WRAP_REPEAT) || (t != M3G_WRAP_CLAMP && t != M3G_WRAP_REPEAT)) {
		IAE("wrapping mode");
		return;
	}
	m3g_texture_set_wrapping((M3GTexture2D *)M3GB_NATIVE(self), s, t);
}

const RtMethod m3gb_texture_methods[] = {M("setBlending", "(I)V", tex_blending), M("setWrapping", "(II)V", tex_wrapping)};
_Static_assert(sizeof(m3gb_texture_methods) / sizeof(m3gb_texture_methods[0]) == M3GB_N_TEXTURE, "method count");

/* ---------------------------------------------------------------- Camera */

void javax_microedition_m3g_Camera__init__(jref self)
{
	M3GB_OBJ(self)->obj = (M3GObject *)m3g_camera_create();
	if (!M3GB_OBJ(self)->obj)
		rt_throw_new(&java_lang_OutOfMemoryError__class, "Camera");
}

static void cam_perspective(jref self, jfloat fovy, jfloat aspect, jfloat n, jfloat f)
{
	if (!(aspect > 0) || !(n > 0) || !(f > 0) || !(fovy > 0) || !(fovy < 180)) {
		IAE("perspective");
		return;
	}
	m3g_camera_set_perspective((M3GCamera *)M3GB_NATIVE(self), fovy, aspect, n, f);
}

/* The projection matrix of the current parameters and the projection type. */
static jint cam_projection(jref self, jref t)
{
	const M3GCamera *c = (const M3GCamera *)M3GB_NATIVE(self);
	if (t)
		m3g_camera_projection(c, M3GB_MAT(t));
	return c->proj_type;
}

const RtMethod m3gb_camera_methods[] = {
	M("setPerspective", "(FFFF)V", cam_perspective), M("getProjection", "(Ljavax/microedition/m3g/Transform;)I", cam_projection),
};
_Static_assert(sizeof(m3gb_camera_methods) / sizeof(m3gb_camera_methods[0]) == M3GB_N_CAMERA, "method count");

/* ---------------------------------------------------------------- Background */

void javax_microedition_m3g_Background__init__(jref self)
{
	M3GB_OBJ(self)->obj = (M3GObject *)m3g_background_create();
	if (!M3GB_OBJ(self)->obj)
		rt_throw_new(&java_lang_OutOfMemoryError__class, "Background");
}

static void bg_color_clear(jref self, jint on) { ((M3GBackground *)M3GB_NATIVE(self))->color_clear = (uint8_t)(on != 0); }
static void bg_depth_clear(jref self, jint on) { ((M3GBackground *)M3GB_NATIVE(self))->depth_clear = (uint8_t)(on != 0); }

const RtMethod m3gb_background_methods[] = {
	M("setColorClearEnable", "(Z)V", bg_color_clear), M("setDepthClearEnable", "(Z)V", bg_depth_clear),
};
_Static_assert(sizeof(m3gb_background_methods) / sizeof(m3gb_background_methods[0]) == M3GB_N_BACKGROUND, "method count");

/* ---------------------------------------------------------------- Image2D and Texture2D made by the game */

/* Largest texture side accepted by Texture2D: 256, the minimum maxTextureDimension of the specification. */
#define MAX_TEXTURE 256

void javax_microedition_m3g_Image2D__init__III(jref self, jint format, jint width, jint height)
{
	if (format < M3G_IMG_ALPHA || format > M3G_IMG_RGBA || width <= 0 || height <= 0) {
		IAE("Image2D");
		return;
	}
	M3GB_OBJ(self)->obj = (M3GObject *)m3g_image_create(format, width, height);
	if (!M3GB_OBJ(self)->obj)
		rt_throw_new(&java_lang_OutOfMemoryError__class, "Image2D");
}

static int power_of_two(int v) { return v > 0 && v <= MAX_TEXTURE && (v & (v - 1)) == 0; }

void javax_microedition_m3g_Texture2D__init__Ljavax_microedition_m3g_Image2D_2(jref self, jref image)
{
	if (rt_nchk(image))
		return;
	M3GImage2D *im = (M3GImage2D *)m3gb_native(image, M3G_T_IMAGE2D);
	if (!im || !power_of_two(im->width) || !power_of_two(im->height)) {
		IAE("Texture2D image size");
		return;
	}
	M3GB_OBJ(self)->obj = (M3GObject *)m3g_texture_create(im);
	if (!M3GB_OBJ(self)->obj)
		rt_throw_new(&java_lang_OutOfMemoryError__class, "Texture2D");
	else
		M3GB_OBJ(self)->link = image; /* the texture keeps its image alive */
}
