/*
 * m3gb_transform.c - javax.microedition.m3g.Transform: a 4x4 matrix (m3g_math.c).
 * Source: JSR-184 API, Transform (row-major set(float[]), post-multiplication, transform(float[]) on 4-vectors).
 * Reliability: certain; the math was already used by the game to place the camera before the binding existed.
 */
#include "m3gbind.h"

#define M(n, d, f) {n, d, (RtFn)f}

void javax_microedition_m3g_Transform__init__(jref self) { m3g_mat_identity(M3GB_MAT(self)); }

static void tr_identity(jref self) { m3g_mat_identity(M3GB_MAT(self)); }

static void tr_set(jref self, jref o)
{
	if (!rt_nchk(o))
		*M3GB_MAT(self) = *M3GB_MAT(o);
}

static void tr_rotate(jref self, jfloat a, jfloat x, jfloat y, jfloat z)
{
	if (a != 0 && x == 0 && y == 0 && z == 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "rotation axis is zero");
		return;
	}
	m3g_mat_post_rotate(M3GB_MAT(self), a, x, y, z);
}

static void tr_translate(jref self, jfloat x, jfloat y, jfloat z) { m3g_mat_post_translate(M3GB_MAT(self), x, y, z); }

static void tr_invert(jref self)
{
	if (!m3g_mat_invert(M3GB_MAT(self)))
		rt_throw_new(&java_lang_ArithmeticException__class, "singular transform");
}

static void tr_set_array(jref self, jref a)
{
	if (rt_nchk(a))
		return;
	if (RT_ALEN(a) < 16)
		rt_throw_new(&java_lang_IllegalArgumentException__class, "matrix needs 16 elements");
	else
		m3g_mat_set(M3GB_MAT(self), RT_ADATA(a, jfloat));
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
		m3g_mat_apply(M3GB_MAT(self), RT_ADATA(a, jfloat) + i, RT_ADATA(a, jfloat) + i);
}

static const RtMethod transform_methods[] = {
	M("setIdentity", "()V", tr_identity), M("invert", "()V", tr_invert),
	M("set", "(Ljavax/microedition/m3g/Transform;)V", tr_set), M("set", "([F)V", tr_set_array), M("transform", "([F)V", tr_transform),
	M("postRotate", "(FFFF)V", tr_rotate), M("postTranslate", "(FFF)V", tr_translate),
};

RtClass javax_microedition_m3g_Transform__class = {.name = "javax/microedition/m3g/Transform", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC, .size = sizeof(struct javax_microedition_m3g_Transform), .methods = transform_methods,
	.nmethods = sizeof(transform_methods) / sizeof(transform_methods[0]), .init_state = RT_INIT_DONE};
