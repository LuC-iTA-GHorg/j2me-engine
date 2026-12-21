/*
 * m3gb_object.c - class hierarchy of javax.microedition.m3g and the wrappers of native objects (m3gbind.h): the
 * holder of a loaded file, one Java object per native object, Object3D.find, finalizers.
 * Source: JSR-184 API (class hierarchy: Object3D, Transformable, Node, Group, World...; Object3D.find).
 * Reliability: certain (hierarchy from the API; ownership is own design).
 */
#include "m3gbind.h"

#include <stddef.h>
#include <stdlib.h>

#define M3GB_CLASS(M_, NAME, SUPER, SIZE, METHODS, N, REFS, NREFS, FIN) \
	RtClass M_##__class = {.name = NAME, .super = SUPER, .flags = RT_ACC_PUBLIC, .size = SIZE, .methods = METHODS, .nmethods = N, \
		.refs = REFS, .nrefs = NREFS, .init_state = RT_INIT_DONE, .finalize = FIN}
#define O3D sizeof(struct javax_microedition_m3g_Object3D)
#define LEAF(M_, NAME, SUPER) M3GB_CLASS(M_, NAME, SUPER, O3D, NULL, 0, NULL, 0, NULL)
#define P "javax/microedition/m3g/"

/* ---------------------------------------------------------------- finalizers */

static void object3d_finalize(jref self)
{
	M3GObject *o = M3GB_NATIVE(self);
	if (M3GB_OBJ(self)->holder || !o)
		return; /* objects of a file are freed with the file */
	if (o->type == M3G_T_CAMERA)
		m3g_camera_free((M3GCamera *)o);
	else if (o->type == M3G_T_BACKGROUND)
		m3g_background_free((M3GBackground *)o);
	else if (o->type == M3G_T_COMPOSITING)
		m3g_compositing_free((M3GCompositing *)o);
	else if (o->type == M3G_T_IMAGE2D)
		m3g_image_free((M3GImage2D *)o);
	else if (o->type == M3G_T_TEXTURE2D)
		m3g_texture_free((M3GTexture2D *)o);
}

/* ---------------------------------------------------------------- hierarchy (JSR-184) */

static const uint16_t object3d_refs[] = {
	offsetof(struct javax_microedition_m3g_Object3D, holder), offsetof(struct javax_microedition_m3g_Object3D, link),
	offsetof(struct javax_microedition_m3g_Object3D, link_cm)};

extern RtClass javax_microedition_m3g_IndexBuffer__class;

M3GB_CLASS(javax_microedition_m3g_Object3D, P "Object3D", &java_lang_Object__class, O3D, m3gb_object3d_methods, M3GB_N_OBJECT3D,
	object3d_refs, 3, object3d_finalize);
LEAF(javax_microedition_m3g_Transformable, P "Transformable", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_Node, P "Node", &javax_microedition_m3g_Transformable__class);
LEAF(javax_microedition_m3g_Group, P "Group", &javax_microedition_m3g_Node__class);
LEAF(javax_microedition_m3g_World, P "World", &javax_microedition_m3g_Group__class);
LEAF(javax_microedition_m3g_Light, P "Light", &javax_microedition_m3g_Node__class);
LEAF(javax_microedition_m3g_Sprite3D, P "Sprite3D", &javax_microedition_m3g_Node__class);
M3GB_CLASS(javax_microedition_m3g_Mesh, P "Mesh", &javax_microedition_m3g_Node__class, O3D, m3gb_mesh_methods, M3GB_N_MESH, NULL, 0,
	NULL);
LEAF(javax_microedition_m3g_MorphingMesh, P "MorphingMesh", &javax_microedition_m3g_Mesh__class);
LEAF(javax_microedition_m3g_SkinnedMesh, P "SkinnedMesh", &javax_microedition_m3g_Mesh__class);
M3GB_CLASS(javax_microedition_m3g_Camera, P "Camera", &javax_microedition_m3g_Node__class, O3D, m3gb_camera_methods, M3GB_N_CAMERA,
	NULL, 0, NULL);
M3GB_CLASS(javax_microedition_m3g_Texture2D, P "Texture2D", &javax_microedition_m3g_Transformable__class, O3D, m3gb_texture_methods,
	M3GB_N_TEXTURE, NULL, 0, NULL);
M3GB_CLASS(javax_microedition_m3g_Appearance, P "Appearance", &javax_microedition_m3g_Object3D__class, O3D, m3gb_appearance_methods,
	M3GB_N_APPEARANCE, NULL, 0, NULL);
M3GB_CLASS(javax_microedition_m3g_Background, P "Background", &javax_microedition_m3g_Object3D__class, O3D, m3gb_background_methods,
	M3GB_N_BACKGROUND, NULL, 0, NULL);
LEAF(javax_microedition_m3g_AnimationController, P "AnimationController", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_AnimationTrack, P "AnimationTrack", &javax_microedition_m3g_Object3D__class);
M3GB_CLASS(javax_microedition_m3g_CompositingMode, P "CompositingMode", &javax_microedition_m3g_Object3D__class, O3D,
	m3gb_compositing_methods, M3GB_N_COMPOSITING, NULL, 0, NULL);
LEAF(javax_microedition_m3g_Fog, P "Fog", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_Image2D, P "Image2D", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_IndexBuffer, P "IndexBuffer", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_TriangleStripArray, P "TriangleStripArray", &javax_microedition_m3g_IndexBuffer__class);
LEAF(javax_microedition_m3g_KeyframeSequence, P "KeyframeSequence", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_Material, P "Material", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_PolygonMode, P "PolygonMode", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_VertexArray, P "VertexArray", &javax_microedition_m3g_Object3D__class);
LEAF(javax_microedition_m3g_VertexBuffer, P "VertexBuffer", &javax_microedition_m3g_Object3D__class);

/* Java class of each object type of the file format (section 12 of the specification). */
static RtClass *class_of(int type)
{
	switch (type) {
	case M3G_T_ANIM_CONTROLLER: return &javax_microedition_m3g_AnimationController__class;
	case M3G_T_ANIM_TRACK: return &javax_microedition_m3g_AnimationTrack__class;
	case M3G_T_APPEARANCE: return &javax_microedition_m3g_Appearance__class;
	case M3G_T_BACKGROUND: return &javax_microedition_m3g_Background__class;
	case M3G_T_CAMERA: return &javax_microedition_m3g_Camera__class;
	case M3G_T_COMPOSITING: return &javax_microedition_m3g_CompositingMode__class;
	case M3G_T_FOG: return &javax_microedition_m3g_Fog__class;
	case M3G_T_POLYGON: return &javax_microedition_m3g_PolygonMode__class;
	case M3G_T_GROUP: return &javax_microedition_m3g_Group__class;
	case M3G_T_IMAGE2D: return &javax_microedition_m3g_Image2D__class;
	case M3G_T_STRIP_ARRAY: return &javax_microedition_m3g_TriangleStripArray__class;
	case M3G_T_LIGHT: return &javax_microedition_m3g_Light__class;
	case M3G_T_MATERIAL: return &javax_microedition_m3g_Material__class;
	case M3G_T_MESH: return &javax_microedition_m3g_Mesh__class;
	case M3G_T_MORPHING: return &javax_microedition_m3g_MorphingMesh__class;
	case M3G_T_SKINNED: return &javax_microedition_m3g_SkinnedMesh__class;
	case M3G_T_TEXTURE2D: return &javax_microedition_m3g_Texture2D__class;
	case M3G_T_SPRITE: return &javax_microedition_m3g_Sprite3D__class;
	case M3G_T_KEYFRAMES: return &javax_microedition_m3g_KeyframeSequence__class;
	case M3G_T_VERTEX_ARRAY: return &javax_microedition_m3g_VertexArray__class;
	case M3G_T_VERTEX_BUFFER: return &javax_microedition_m3g_VertexBuffer__class;
	case M3G_T_WORLD: return &javax_microedition_m3g_World__class;
	default: return &javax_microedition_m3g_Object3D__class;
	}
}

/* ---------------------------------------------------------------- holder of a loaded file */

struct m3gb_holder {
	struct java_lang_Object super;
	jref wrappers;  /* Object3D[count + 1]: wrapper of object i, or NULL until asked for */
	M3GFile *file;  /* owned */
};

static M3GFile **live;  /* files of the holders not yet collected */
static size_t nlive, caplive;

static void holder_finalize(jref self)
{
	M3GFile *f = ((struct m3gb_holder *)self)->file;
	for (size_t i = 0; i < nlive; i++)
		if (live[i] == f) {
			live[i] = live[--nlive];
			break;
		}
	m3g_file_free(f);
}

static const uint16_t holder_refs[] = {offsetof(struct m3gb_holder, wrappers)};
static RtClass holder_class = {.name = "j2me/m3g/FileHolder", .super = &java_lang_Object__class, .size = sizeof(struct m3gb_holder),
	.refs = holder_refs, .nrefs = 1, .init_state = RT_INIT_DONE, .finalize = holder_finalize};

jref m3gb_file_holder(M3GFile *file)
{
	if (nlive == caplive) {
		size_t cap = caplive ? caplive * 2 : 8;
		M3GFile **n = realloc(live, cap * sizeof *n);
		if (!n) {
			m3g_file_free(file);
			rt_throw_new(&java_lang_OutOfMemoryError__class, "M3G file list");
			return NULL;
		}
		live = n;
		caplive = cap;
	}
	RT_NATIVE_FRAME(F, r, 1, "m3gb_file_holder");
	r[0] = rt_new(&holder_class); /* rt_alloc aborts when memory runs out: never NULL */
	((struct m3gb_holder *)r[0])->file = file;
	live[nlive++] = file; /* from now on the finalizer frees the file */
	jref arr = rt_new_array(rt_array_of(&javax_microedition_m3g_Object3D__class), (jint)file->count + 1);
	((struct m3gb_holder *)r[0])->wrappers = arr;
	rt_leave(&F);
	return arr ? r[0] : NULL;
}

jref m3gb_wrap(jref holder, M3GObject *obj)
{
	if (!obj || !holder)
		return NULL;
	struct m3gb_holder *h = (struct m3gb_holder *)holder;
	if (obj->index == 0 || obj->index > h->file->count)
		return NULL; /* not an object of this file */
	jref w = RT_ADATA(h->wrappers, jref)[obj->index];
	if (w)
		return w;
	RT_NATIVE_FRAME(F, r, 1, "m3gb_wrap");
	r[0] = holder;
	w = rt_new(class_of(obj->type));
	M3GB_OBJ(w)->holder = r[0];
	M3GB_OBJ(w)->obj = obj;
	RT_ADATA(((struct m3gb_holder *)r[0])->wrappers, jref)[obj->index] = w;
	rt_leave(&F);
	return w;
}

jref m3gb_wrap_from(jref from, M3GObject *obj)
{
	if (obj && obj == M3GB_NATIVE(from))
		return from;
	return m3gb_wrap(M3GB_OBJ(from)->holder, obj);
}

M3GObject *m3gb_native(jref o, int type)
{
	if (rt_nchk(o))
		return NULL;
	M3GObject *n = M3GB_NATIVE(o);
	return n && n->type == type ? n : NULL;
}

void m3gb_each_image(void (*fn)(M3GImage2D *im))
{
	for (size_t i = 0; i < nlive; i++)
		for (uint32_t k = 1; k <= live[i]->count; k++) {
			M3GObject *o = live[i]->objs[k];
			if (o && o->type == M3G_T_IMAGE2D)
				fn((M3GImage2D *)o);
		}
}
