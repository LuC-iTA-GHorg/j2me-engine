/*
 * lcd_region.c - Graphics.drawRegion (a region of an image with one of the 8 Sprite transforms and an anchor)
 * and Image.getRGB (ARGB values of a rectangle of an image).
 * Images are kept at the scale of the screen surface (lcd_cfg.scale): getRGB returns, for every logical pixel,
 * the top left pixel of its scale x scale cell. Fills, lines and copies of images at scale 1 cover whole cells,
 * so for them this is exactly the logical pixel; for HD or Scale2x pixels it is the HD pixel at that corner.
 * Source: MIDP 2.0 Graphics.drawRegion (IllegalArgumentException for the same image as the destination, an
 * invalid transform or anchor, a region outside the image; NullPointerException for a null image) and
 * Image.getRGB (IllegalArgumentException for a rectangle outside the image or |scanlength| < width,
 * ArrayIndexOutOfBoundsException for an array too small). Reliability: certain.
 */
#include "lcdui.h"

void javax_microedition_lcdui_Graphics_drawRegion__Ljavax_microedition_lcdui_Image_2IIIIIIII(jref g, jref img, jint sx, jint sy,
	jint w, jint h, jint t, jint x, jint y, jint anchor)
{
	if (rt_nchk(img))
		return;
	struct javax_microedition_lcdui_Image *im = LCD_IMG(img);
	int bad = LCD_GR(g)->owner == img || t < 0 || t > 7 || w < 0 || h < 0 || sx < 0 || sy < 0 || sx + w > im->width ||
		sy + h > im->height;
	int tw = (t & 4) ? h : w, th = (t & 4) ? w : h;
	if (bad || lcd_anchor_box(anchor, tw, th, &x, &y) != 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "drawRegion");
		return;
	}
	if (w == 0 || h == 0)
		return;
	LcdClip c;
	lcd_graphics_clip(g, &c);
	lcd_blit_transform(LCD_GR(g)->target, &c, &im->surf, sx, sy, w, h, t, x + LCD_GR(g)->tx, y + LCD_GR(g)->ty);
}

void javax_microedition_lcdui_Image_getRGB___3IIIIIII(jref self, jref data, jint off, jint scan, jint x, jint y, jint w, jint h)
{
	if (rt_nchk(data))
		return;
	struct javax_microedition_lcdui_Image *im = LCD_IMG(self);
	if (x < 0 || y < 0 || w < 0 || h < 0 || x + w > im->width || y + h > im->height || (scan < 0 ? -scan : scan) < w) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "getRGB rectangle");
		return;
	}
	if (w == 0 || h == 0)
		return;
	jlong first = (jlong)off, last = (jlong)off + (jlong)(h - 1) * scan;
	jlong lo = first < last ? first : last, hi = (first > last ? first : last) + w - 1;
	if (off < 0 || lo < 0 || hi >= RT_ALEN(data)) {
		rt_throw_new(&java_lang_ArrayIndexOutOfBoundsException__class, "getRGB array");
		return;
	}
	const LcdSurface *s = &im->surf;
	int k = s->scale, pitch = s->w * k;
	jint *out = RT_ADATA(data, jint);
	for (int j = 0; j < h; j++)
		for (int i = 0; i < w; i++) {
			uint32_t v = s->px[(size_t)((y + j) * k) * (size_t)pitch + (size_t)((x + i) * k)];
			out[off + j * scan + i] = (jint)(im->mutable_ ? (v | 0xFF000000u) : v);
		}
}
