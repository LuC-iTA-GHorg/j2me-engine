/*
 * m3gb_compositing.c - javax.microedition.m3g.CompositingMode (constructor, blending, alpha threshold, depth test and
 * write) and Appearance.getCompositingMode / setCompositingMode, on the objects of the M3G module.
 * Source: JSR-184 API (CompositingMode: ALPHA 64, ALPHA_ADD 65, MODULATE 66, MODULATE_X2 67, REPLACE 68;
 * IllegalArgumentException for another blending mode and for an alpha threshold outside [0, 1]; defaults in
 * m3g_compositing_create) and the M3G file format, where the threshold is a byte 0..255 (m3g_parse_app.c).
 * Reliability: certain for the API contracts; the float threshold becomes round(threshold * 255), the scale of the file
 * format the renderer uses (own choice of rounding). The renderer has no depth buffer (docs/M3G.md): depth test and
 * write are stored and read back, and do not change the drawing.
 */
#include "m3gbind.h"

#define M(n, d, f) {n, d, (RtFn)f}
#define IAE(msg) rt_throw_new(&java_lang_IllegalArgumentException__class, msg)
#define CM(self) ((M3GCompositing *)M3GB_NATIVE(self))

void javax_microedition_m3g_CompositingMode__init__(jref self)
{
	M3GB_OBJ(self)->obj = (M3GObject *)m3g_compositing_create();
	if (!M3GB_OBJ(self)->obj)
		rt_throw_new(&java_lang_OutOfMemoryError__class, "CompositingMode");
}

static void cm_set_blending(jref self, jint mode)
{
	if (mode < M3G_BLEND_ALPHA || mode > M3G_BLEND_REPLACE) {
		IAE("blending mode");
		return;
	}
	CM(self)->blending = (uint8_t)mode;
}

static jint cm_blending(jref self) { return CM(self)->blending; }

static void cm_set_alpha_threshold(jref self, jfloat t)
{
	if (!(t >= 0.0f && t <= 1.0f)) {
		IAE("alpha threshold");
		return;
	}
	CM(self)->alpha_threshold = (uint8_t)(t * 255.0f + 0.5f);
}

static jfloat cm_alpha_threshold(jref self) { return CM(self)->alpha_threshold / 255.0f; }
static void cm_set_depth_test(jref self, jint on) { CM(self)->depth_test = (uint8_t)(on != 0); }
static void cm_set_depth_write(jref self, jint on) { CM(self)->depth_write = (uint8_t)(on != 0); }

const RtMethod m3gb_compositing_methods[] = {
	M("setBlending", "(I)V", cm_set_blending), M("getBlending", "()I", cm_blending),
	M("setAlphaThreshold", "(F)V", cm_set_alpha_threshold), M("getAlphaThreshold", "()F", cm_alpha_threshold),
	M("setDepthTestEnable", "(Z)V", cm_set_depth_test), M("setDepthWriteEnable", "(Z)V", cm_set_depth_write),
};
_Static_assert(sizeof(m3gb_compositing_methods) / sizeof(m3gb_compositing_methods[0]) == M3GB_N_COMPOSITING, "method count");

/* ---------------------------------------------------------------- Appearance */

/* The CompositingMode set with setCompositingMode is the object kept in link_cm; one of the file is its wrapper. */
jref m3gb_app_get_compositing(jref self)
{
	M3GCompositing *cm = ((M3GAppearance *)M3GB_NATIVE(self))->compositing;
	jref set = M3GB_OBJ(self)->link_cm;
	if (set && M3GB_NATIVE(set) == (M3GObject *)cm)
		return set;
	return m3gb_wrap_from(self, (M3GObject *)cm);
}

void m3gb_app_set_compositing(jref self, jref cm)
{
	M3GCompositing *m = NULL;
	if (cm && !(m = (M3GCompositing *)m3gb_native(cm, M3G_T_COMPOSITING)))
		return;
	m3g_appearance_set_compositing((M3GAppearance *)M3GB_NATIVE(self), m);
	M3GB_OBJ(self)->link_cm = cm; /* the native pointer stays valid while the Java object lives */
}
