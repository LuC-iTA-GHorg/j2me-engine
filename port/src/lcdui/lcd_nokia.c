/*
 * lcd_nokia.c - Nokia UI API com.nokia.mid.ui.DirectUtils (getDirectGraphics, createImage with a colour) and
 * DirectGraphics.drawImage (an image flipped and rotated, with an anchor), on the Graphics of lcd_graphics.c.
 * A DirectGraphics is a small object that refers to its Graphics, so clip, translation and colour are shared, as the
 * API requires. Only drawImage is provided: it is the one method the known games call (Pyramid Bloxx versions with
 * the Nokia API, `--list-externals`).
 * Source: Nokia UI API 1.1 (DirectGraphics: FLIP_HORIZONTAL 0x2000, FLIP_VERTICAL 0x4000, ROTATE_90/180/270 = 90,
 * 180, 270 degrees counter-clockwise; IllegalArgumentException for an invalid manipulation, NullPointerException for
 * a null image; the anchor is the one of Graphics.drawImage) and MIDP 2.0 Sprite transforms (TRANS_*: mirror, then
 * clockwise rotation). Reliability: certain for the flips and for the rotations alone; for a flip combined with a
 * rotation the flip is applied first, not confirmed on a device (no known game uses it); NullPointerException from
 * getDirectGraphics(null) is own choice (the API does not say).
 */
#include "lcdui.h"

#include <stddef.h>

#define FLIP_H 0x2000
#define FLIP_V 0x4000

struct j2me_nokia_DirectGraphicsImpl {
	struct java_lang_Object super;
	jref graphics;
};

/* Sprite transform of (mirror, clockwise rotation / 90): TRANS_NONE 0, ROT90 5, ROT180 3, ROT270 6, MIRROR 2,
 * MIRROR_ROT90 7, MIRROR_ROT180 1, MIRROR_ROT270 4. */
static const jint SPRITE_OF[2][4] = {{0, 5, 3, 6}, {2, 7, 1, 4}};

/* Sprite transform of a DirectGraphics manipulation, or -1 if it is not valid. A vertical flip is a horizontal flip
 * and a half turn; the counter-clockwise rotation r is the clockwise rotation 360 - r. */
static jint sprite_transform(jint manipulation)
{
	jint rot = manipulation & ~(FLIP_H | FLIP_V), mirror = 0, quarter = 0;
	if (rot != 0 && rot != 90 && rot != 180 && rot != 270)
		return -1;
	if (manipulation & FLIP_H)
		mirror ^= 1;
	if (manipulation & FLIP_V)
		mirror ^= 1, quarter += 2;
	quarter += (4 - rot / 90) % 4;
	return SPRITE_OF[mirror][quarter % 4];
}

static void dg_draw_image(jref self, jref img, jint x, jint y, jint anchor, jint manipulation)
{
	jint t = sprite_transform(manipulation);
	if (rt_nchk(img))
		return;
	if (t < 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "DirectGraphics.drawImage manipulation");
		return;
	}
	struct javax_microedition_lcdui_Image *im = LCD_IMG(img);
	javax_microedition_lcdui_Graphics_drawRegion__Ljavax_microedition_lcdui_Image_2IIIIIIII(
		((struct j2me_nokia_DirectGraphicsImpl *)self)->graphics, img, 0, 0, im->width, im->height, t, x, y, anchor);
}

RtClass com_nokia_mid_ui_DirectUtils__class = {.name = "com/nokia/mid/ui/DirectUtils", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
RtClass com_nokia_mid_ui_DirectGraphics__class = {.name = "com/nokia/mid/ui/DirectGraphics",
	.flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};

static const RtMethod dg_methods[] = {
	{"drawImage", "(Ljavax/microedition/lcdui/Image;IIII)V", (RtFn)dg_draw_image},
};
static const uint16_t dg_refs[] = {offsetof(struct j2me_nokia_DirectGraphicsImpl, graphics)};
static RtClass *const dg_ifaces[] = {&com_nokia_mid_ui_DirectGraphics__class};
static RtClass dg_impl_class = {
	.name = "j2me/nokia/DirectGraphicsImpl", .super = &java_lang_Object__class, .interfaces = dg_ifaces, .ninterfaces = 1,
	.size = sizeof(struct j2me_nokia_DirectGraphicsImpl), .refs = dg_refs, .nrefs = 1, .methods = dg_methods,
	.nmethods = sizeof(dg_methods) / sizeof(dg_methods[0]), .init_state = RT_INIT_DONE,
};

/* DirectUtils.getDirectGraphics(Graphics): a DirectGraphics drawing through g (NullPointerException for null). */
jref com_nokia_mid_ui_DirectUtils_getDirectGraphics__Ljavax_microedition_lcdui_Graphics_2(jref g)
{
	if (rt_nchk(g))
		return NULL;
	jref dg = rt_new(&dg_impl_class);
	if (dg)
		((struct j2me_nokia_DirectGraphicsImpl *)dg)->graphics = g;
	return dg;
}

/* DirectUtils.createImage(width, height, ARGBcolor): a mutable image filled with a colour that may be transparent. */
jref com_nokia_mid_ui_DirectUtils_createImage__III(jint w, jint h, jint argb) { return lcd_image_mutable(w, h, (uint32_t)argb); }
