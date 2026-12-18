/*
 * stub_m3g.c - STUB of javax.microedition.m3g (JSR-184): the class hierarchy (so that checkcast and
 * instanceof work) and the calls a game makes; rendering does nothing, Loader.load returns an empty array.
 * Transform and the Camera projection compute for real (m3g_math.c). The real M3G module (port/src/m3g) will be
 * bridged here. Source: JSR-184 API. Reliability: stub (Transform and Camera: certain).
 */
#include "midp.h"
#include "m3g_math.h"

#define M(n, d, f) {n, d, (RtFn)f}
#define CLASS(M_, NAME, SUPER, SIZE, METHODS, N) \
	RtClass M_##__class = {.name = NAME, .super = SUPER, .flags = RT_ACC_PUBLIC, .size = SIZE, .methods = METHODS, .nmethods = N, \
		.init_state = RT_INIT_DONE}
#define OBJ sizeof(struct java_lang_Object)

extern RtClass javax_microedition_m3g_Object3D__class, javax_microedition_m3g_Transformable__class;
extern RtClass javax_microedition_m3g_Node__class, javax_microedition_m3g_Group__class, javax_microedition_m3g_Graphics3D__class;

/* ---------------------------------------------------------------- hierarchy */

CLASS(javax_microedition_m3g_Object3D, "javax/microedition/m3g/Object3D", &java_lang_Object__class, OBJ, NULL, 0);
CLASS(javax_microedition_m3g_Transformable, "javax/microedition/m3g/Transformable", &javax_microedition_m3g_Object3D__class, OBJ, NULL, 0);
CLASS(javax_microedition_m3g_Node, "javax/microedition/m3g/Node", &javax_microedition_m3g_Transformable__class, OBJ, NULL, 0);
CLASS(javax_microedition_m3g_Group, "javax/microedition/m3g/Group", &javax_microedition_m3g_Node__class, OBJ, NULL, 0);
CLASS(javax_microedition_m3g_Material, "javax/microedition/m3g/Material", &javax_microedition_m3g_Object3D__class, OBJ, NULL, 0);

/* ---------------------------------------------------------------- World, Mesh, Appearance, Texture2D */

static jref world_find(jref self, jint id) { (void)self, (void)id; return NULL; }
static const RtMethod world_methods[] = {M("find", "(I)Ljavax/microedition/m3g/Object3D;", world_find)};
CLASS(javax_microedition_m3g_World, "javax/microedition/m3g/World", &javax_microedition_m3g_Group__class, OBJ, world_methods, 1);

static jint mesh_submeshes(jref self) { (void)self; return 0; }
static jref mesh_appearance(jref self, jint i) { (void)self, (void)i; return NULL; }
static const RtMethod mesh_methods[] = {
	M("getSubmeshCount", "()I", mesh_submeshes),
	M("getAppearance", "(I)Ljavax/microedition/m3g/Appearance;", mesh_appearance),
};
CLASS(javax_microedition_m3g_Mesh, "javax/microedition/m3g/Mesh", &javax_microedition_m3g_Node__class, OBJ, mesh_methods, 2);

static jref app_texture(jref self, jint i) { (void)self, (void)i; return NULL; }
static void app_material(jref self, jref m) { (void)self, (void)m; }
static const RtMethod appearance_methods[] = {
	M("getTexture", "(I)Ljavax/microedition/m3g/Texture2D;", app_texture),
	M("setMaterial", "(Ljavax/microedition/m3g/Material;)V", app_material),
};
CLASS(javax_microedition_m3g_Appearance, "javax/microedition/m3g/Appearance", &javax_microedition_m3g_Object3D__class, OBJ,
	appearance_methods, 2);

static void tex_blending(jref self, jint b) { (void)self, (void)b; }
static void tex_wrapping(jref self, jint s, jint t) { (void)self, (void)s, (void)t; }
static const RtMethod texture_methods[] = {M("setBlending", "(I)V", tex_blending), M("setWrapping", "(II)V", tex_wrapping)};
CLASS(javax_microedition_m3g_Texture2D, "javax/microedition/m3g/Texture2D", &javax_microedition_m3g_Transformable__class, OBJ,
	texture_methods, 2);

/* ---------------------------------------------------------------- Camera, Background */

/* Transform and Camera compute for real (m3g_math.c, JSR-184 semantics): games place the camera with them before
 * anything is drawn (a game can move it back until a projected point is low enough, a loop that never ends
 * when the projection does nothing). Rendering stays a stub. */
struct m3g_Transform { struct java_lang_Object super; M3GMatrix m; };
struct m3g_Camera { struct java_lang_Object super; M3GMatrix proj; };
#define TR(o) (&((struct m3g_Transform *)(o))->m)

void javax_microedition_m3g_Camera__init__(jref self) { m3g_mat_identity(&((struct m3g_Camera *)self)->proj); }

static void cam_perspective(jref self, jfloat fovy, jfloat aspect, jfloat n, jfloat f)
{
	if (aspect <= 0 || n <= 0 || f <= 0 || fovy <= 0 || fovy >= 180) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "perspective");
		return;
	}
	m3g_mat_perspective(&((struct m3g_Camera *)self)->proj, fovy, aspect, n, f);
}

static jint cam_projection(jref self, jref t)
{
	if (t)
		*TR(t) = ((struct m3g_Camera *)self)->proj;
	return 49; /* Camera.PERSPECTIVE */
}

static const RtMethod camera_methods[] = {
	M("setPerspective", "(FFFF)V", cam_perspective),
	M("getProjection", "(Ljavax/microedition/m3g/Transform;)I", cam_projection),
};
CLASS(javax_microedition_m3g_Camera, "javax/microedition/m3g/Camera", &javax_microedition_m3g_Node__class, sizeof(struct m3g_Camera),
	camera_methods, 2);

void javax_microedition_m3g_Background__init__(jref self) { (void)self; }
static void bg_enable(jref self, jint on) { (void)self, (void)on; }
static const RtMethod background_methods[] = {M("setColorClearEnable", "(Z)V", bg_enable), M("setDepthClearEnable", "(Z)V", bg_enable)};
CLASS(javax_microedition_m3g_Background, "javax/microedition/m3g/Background", &javax_microedition_m3g_Object3D__class, OBJ,
	background_methods, 2);

/* ---------------------------------------------------------------- Transform */

void javax_microedition_m3g_Transform__init__(jref self) { m3g_mat_identity(TR(self)); }
static void tr_identity(jref self) { m3g_mat_identity(TR(self)); }
static void tr_set(jref self, jref o) { if (!rt_nchk(o)) *TR(self) = *TR(o); }
static void tr_rotate(jref self, jfloat a, jfloat x, jfloat y, jfloat z) { m3g_mat_post_rotate(TR(self), a, x, y, z); }
static void tr_translate(jref self, jfloat x, jfloat y, jfloat z) { m3g_mat_post_translate(TR(self), x, y, z); }

static void tr_invert(jref self)
{
	if (!m3g_mat_invert(TR(self)))
		rt_throw_new(&java_lang_ArithmeticException__class, "singular transform");
}

static void tr_set_array(jref self, jref a)
{
	if (rt_nchk(a))
		return;
	if (RT_ALEN(a) < 16)
		rt_throw_new(&java_lang_IllegalArgumentException__class, "matrix needs 16 elements");
	else
		m3g_mat_set(TR(self), RT_ADATA(a, jfloat));
}

static void tr_transform(jref self, jref a)
{
	if (rt_nchk(a))
		return;
	if (RT_ALEN(a) % 4) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "vector length is not a multiple of 4");
		return;
	}
	for (jint i = 0; i < RT_ALEN(a); i += 4)
		m3g_mat_apply(TR(self), RT_ADATA(a, jfloat) + i, RT_ADATA(a, jfloat) + i);
}

static const RtMethod transform_methods[] = {
	M("setIdentity", "()V", tr_identity), M("invert", "()V", tr_invert),
	M("set", "(Ljavax/microedition/m3g/Transform;)V", tr_set), M("set", "([F)V", tr_set_array), M("transform", "([F)V", tr_transform),
	M("postRotate", "(FFFF)V", tr_rotate), M("postTranslate", "(FFF)V", tr_translate),
};
CLASS(javax_microedition_m3g_Transform, "javax/microedition/m3g/Transform", &java_lang_Object__class, sizeof(struct m3g_Transform),
	transform_methods, sizeof(transform_methods) / sizeof(transform_methods[0]));

/* ---------------------------------------------------------------- Graphics3D, Loader */

static jref the_g3d;

jref javax_microedition_m3g_Graphics3D_getInstance__(void)
{
	if (!the_g3d) {
		rt_root_add(&the_g3d);
		the_g3d = rt_new(&javax_microedition_m3g_Graphics3D__class);
	}
	return the_g3d;
}

static void g3d_nop(jref self) { (void)self; }
static void g3d_ref(jref self, jref o) { (void)self, (void)o; }
static void g3d_ref2(jref self, jref a, jref b) { (void)self, (void)a, (void)b; }
static void g3d_bind(jref self, jref target, jint depth, jint hints) { (void)self, (void)target, (void)depth, (void)hints; }
static const RtMethod g3d_methods[] = {
	M("bindTarget", "(Ljava/lang/Object;ZI)V", g3d_bind), M("releaseTarget", "()V", g3d_nop), M("resetLights", "()V", g3d_nop),
	M("clear", "(Ljavax/microedition/m3g/Background;)V", g3d_ref),
	M("render", "(Ljavax/microedition/m3g/Node;Ljavax/microedition/m3g/Transform;)V", g3d_ref2),
	M("setCamera", "(Ljavax/microedition/m3g/Camera;Ljavax/microedition/m3g/Transform;)V", g3d_ref2),
};
CLASS(javax_microedition_m3g_Graphics3D, "javax/microedition/m3g/Graphics3D", &java_lang_Object__class, OBJ, g3d_methods,
	sizeof(g3d_methods) / sizeof(g3d_methods[0]));

jref javax_microedition_m3g_Loader_load__Ljava_lang_String_2(jref name)
{
	return rt_nchk(name) ? NULL : rt_new_array(rt_array_of(&javax_microedition_m3g_Object3D__class), 0);
}

CLASS(javax_microedition_m3g_Loader, "javax/microedition/m3g/Loader", &java_lang_Object__class, OBJ, NULL, 0);
