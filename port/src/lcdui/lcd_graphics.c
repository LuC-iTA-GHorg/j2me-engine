/*
 * lcd_graphics.c - javax.microedition.lcdui.Graphics: colour, translation, clip, stroke, font, rectangles,
 * triangles, lines, images with anchors and strings (drawn by lcd_font.c). The target is an LcdSurface: the screen or a
 * mutable Image. Source: MIDP 2.0 Graphics (drawRect covers w+1 x h+1 pixels, fillRect w x h, anchors, clip
 * relative to the translation, IllegalArgumentException for bad anchors). Reliability: certain.
 */
#include "lcdui.h"

#define GR LCD_GR
#define M(n, d, f) {n, d, (RtFn)f}


jref lcd_graphics_new(LcdSurface *target, jref owner)
{
	jref g = rt_new(&javax_microedition_lcdui_Graphics__class);
	GR(g)->target = target;
	GR(g)->owner = owner;
	lcd_graphics_reset(g, target->w, target->h);
	return g;
}

void lcd_graphics_reset(jref g, int w, int h)
{
	GR(g)->color = 0;
	GR(g)->tx = GR(g)->ty = 0;
	GR(g)->cx = GR(g)->cy = 0;
	GR(g)->cw = w;
	GR(g)->ch = h;
	GR(g)->stroke = 0;
	GR(g)->font = NULL;
}

void lcd_graphics_clip(jref g, LcdClip *c)
{
	const LcdSurface *s = GR(g)->target;
	c->x0 = GR(g)->cx > 0 ? GR(g)->cx : 0;
	c->y0 = GR(g)->cy > 0 ? GR(g)->cy : 0;
	c->x1 = GR(g)->cx + GR(g)->cw < s->w ? GR(g)->cx + GR(g)->cw : s->w;
	c->y1 = GR(g)->cy + GR(g)->ch < s->h ? GR(g)->cy + GR(g)->ch : s->h;
}

static uint32_t argb(jref g) { return 0xFF000000u | (uint32_t)GR(g)->color; }

void javax_microedition_lcdui_Graphics_setColor__I(jref g, jint rgb) { GR(g)->color = rgb & 0xFFFFFF; }

void javax_microedition_lcdui_Graphics_setColor__III(jref g, jint r, jint gr, jint b)
{
	if ((r | gr | b) & ~255) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "colour component out of range");
		return;
	}
	GR(g)->color = r << 16 | gr << 8 | b;
}

jint javax_microedition_lcdui_Graphics_getColor__(jref g) { return GR(g)->color; }
void javax_microedition_lcdui_Graphics_setFont__Ljavax_microedition_lcdui_Font_2(jref g, jref f) { GR(g)->font = f; }
jref javax_microedition_lcdui_Graphics_getFont__(jref g) { return GR(g)->font; }

void javax_microedition_lcdui_Graphics_setStrokeStyle__I(jref g, jint s)
{
	if (s != 0 && s != 1) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "stroke style");
		return;
	}
	GR(g)->stroke = s;
}

jint javax_microedition_lcdui_Graphics_getStrokeStyle__(jref g) { return GR(g)->stroke; }
jint javax_microedition_lcdui_Graphics_getClipX__(jref g) { return GR(g)->cx - GR(g)->tx; }
jint javax_microedition_lcdui_Graphics_getClipY__(jref g) { return GR(g)->cy - GR(g)->ty; }
jint javax_microedition_lcdui_Graphics_getClipWidth__(jref g) { return GR(g)->cw; }
jint javax_microedition_lcdui_Graphics_getClipHeight__(jref g) { return GR(g)->ch; }
jint javax_microedition_lcdui_Graphics_getTranslateX__(jref g) { return GR(g)->tx; }
jint javax_microedition_lcdui_Graphics_getTranslateY__(jref g) { return GR(g)->ty; }

void javax_microedition_lcdui_Graphics_translate__II(jref g, jint x, jint y)
{
	GR(g)->tx += x;
	GR(g)->ty += y;
}

void javax_microedition_lcdui_Graphics_setClip__IIII(jref g, jint x, jint y, jint w, jint h)
{
	GR(g)->cx = x + GR(g)->tx;
	GR(g)->cy = y + GR(g)->ty;
	GR(g)->cw = w > 0 ? w : 0;
	GR(g)->ch = h > 0 ? h : 0;
}

void javax_microedition_lcdui_Graphics_clipRect__IIII(jref g, jint x, jint y, jint w, jint h)
{
	jint x0 = x + GR(g)->tx, y0 = y + GR(g)->ty, x1 = x0 + w, y1 = y0 + h;
	jint cx1 = GR(g)->cx + GR(g)->cw, cy1 = GR(g)->cy + GR(g)->ch;
	if (x0 < GR(g)->cx) x0 = GR(g)->cx;
	if (y0 < GR(g)->cy) y0 = GR(g)->cy;
	if (x1 > cx1) x1 = cx1;
	if (y1 > cy1) y1 = cy1;
	GR(g)->cx = x0;
	GR(g)->cy = y0;
	GR(g)->cw = x1 > x0 ? x1 - x0 : 0;
	GR(g)->ch = y1 > y0 ? y1 - y0 : 0;
}

void javax_microedition_lcdui_Graphics_fillRect__IIII(jref g, jint x, jint y, jint w, jint h)
{
	LcdClip c;
	lcd_graphics_clip(g, &c);
	lcd_fill(GR(g)->target, &c, x + GR(g)->tx, y + GR(g)->ty, w, h, argb(g));
}

void javax_microedition_lcdui_Graphics_fillTriangle__IIIIII(jref g, jint x1, jint y1, jint x2, jint y2, jint x3, jint y3)
{
	LcdClip c;
	jint tx = GR(g)->tx, ty = GR(g)->ty;
	int xs[3] = {x1 + tx, x2 + tx, x3 + tx}, ys[3] = {y1 + ty, y2 + ty, y3 + ty};
	lcd_graphics_clip(g, &c);
	lcd_triangle(GR(g)->target, &c, xs, ys, argb(g));
}

void javax_microedition_lcdui_Graphics_drawLine__IIII(jref g, jint x0, jint y0, jint x1, jint y1)
{
	LcdClip c;
	jint tx = GR(g)->tx, ty = GR(g)->ty;
	lcd_graphics_clip(g, &c);
	lcd_line(GR(g)->target, &c, x0 + tx, y0 + ty, x1 + tx, y1 + ty, argb(g), GR(g)->stroke);
}

void javax_microedition_lcdui_Graphics_drawRect__IIII(jref g, jint x, jint y, jint w, jint h)
{
	if (w < 0 || h < 0)
		return;
	if (GR(g)->stroke == 0 && (w < 2 || h < 2)) {
		javax_microedition_lcdui_Graphics_fillRect__IIII(g, x, y, w + 1, h + 1);
		return;
	}
	javax_microedition_lcdui_Graphics_drawLine__IIII(g, x, y, x + w, y);
	javax_microedition_lcdui_Graphics_drawLine__IIII(g, x, y + h, x + w, y + h);
	javax_microedition_lcdui_Graphics_drawLine__IIII(g, x, y + 1, x, y + h - 1);
	javax_microedition_lcdui_Graphics_drawLine__IIII(g, x + w, y + 1, x + w, y + h - 1);
}

int lcd_anchor_parts(jint anchor, int middle, int *hz, int *vt)
{
	int vmask = LCD_TOP | LCD_BOTTOM | middle;
	*hz = anchor & LCD_HMASK;
	*vt = anchor & vmask;
	if (anchor == 0)
		return 0;
	if ((anchor & ~(LCD_HMASK | vmask)) || !*hz || !*vt || (*hz & (*hz - 1)) || (*vt & (*vt - 1)))
		return -1;
	return 0;
}

/* Moves (x, y) from the anchor point to the top left corner of a w x h box; -1 if the anchor is not valid. */
int lcd_anchor_box(jint anchor, int w, int h, jint *x, jint *y)
{
	int hz, vt;
	if (lcd_anchor_parts(anchor, LCD_VCENTER, &hz, &vt) != 0)
		return -1;
	if (hz == LCD_HCENTER)
		*x -= w / 2;
	else if (hz == LCD_RIGHT)
		*x -= w;
	if (vt == LCD_VCENTER)
		*y -= h / 2;
	else if (vt == LCD_BOTTOM)
		*y -= h;
	return 0;
}

void javax_microedition_lcdui_Graphics_drawImage__Ljavax_microedition_lcdui_Image_2III(jref g, jref img, jint x, jint y, jint anchor)
{
	if (rt_nchk(img))
		return;
	int w = LCD_IMG(img)->width, h = LCD_IMG(img)->height;
	if (lcd_anchor_box(anchor, w, h, &x, &y) != 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "anchor");
		return;
	}
	LcdClip c;
	lcd_graphics_clip(g, &c);
	lcd_blit(GR(g)->target, &c, &LCD_IMG(img)->surf, 0, 0, w, h, x + GR(g)->tx, y + GR(g)->ty);
}

void javax_microedition_lcdui_Graphics_drawString__Ljava_lang_String_2III(jref g, jref s, jint x, jint y, jint anchor)
{
	if (rt_nchk(s))
		return;
	lcd_font_draw(g, GR(g)->font, RT_STR_CHARS(s), RT_STR_LEN(s), x, y, anchor);
}

void javax_microedition_lcdui_Graphics_drawChar__CIII(jref g, jint ch, jint x, jint y, jint anchor)
{
	jchar c = (jchar)ch;
	lcd_font_draw(g, GR(g)->font, &c, 1, x, y, anchor);
}

static const RtMethod graphics_methods[] = {
	M("fillRect", "(IIII)V", javax_microedition_lcdui_Graphics_fillRect__IIII),
	M("fillTriangle", "(IIIIII)V", javax_microedition_lcdui_Graphics_fillTriangle__IIIIII),
	M("drawRect", "(IIII)V", javax_microedition_lcdui_Graphics_drawRect__IIII),
	M("drawLine", "(IIII)V", javax_microedition_lcdui_Graphics_drawLine__IIII),
	M("setColor", "(I)V", javax_microedition_lcdui_Graphics_setColor__I),
	M("setColor", "(III)V", javax_microedition_lcdui_Graphics_setColor__III),
	M("getColor", "()I", javax_microedition_lcdui_Graphics_getColor__),
	M("setFont", "(Ljavax/microedition/lcdui/Font;)V", javax_microedition_lcdui_Graphics_setFont__Ljavax_microedition_lcdui_Font_2),
	M("getFont", "()Ljavax/microedition/lcdui/Font;", javax_microedition_lcdui_Graphics_getFont__),
	M("setStrokeStyle", "(I)V", javax_microedition_lcdui_Graphics_setStrokeStyle__I),
	M("getStrokeStyle", "()I", javax_microedition_lcdui_Graphics_getStrokeStyle__),
	M("getClipX", "()I", javax_microedition_lcdui_Graphics_getClipX__),
	M("getClipY", "()I", javax_microedition_lcdui_Graphics_getClipY__),
	M("getClipWidth", "()I", javax_microedition_lcdui_Graphics_getClipWidth__),
	M("getClipHeight", "()I", javax_microedition_lcdui_Graphics_getClipHeight__),
	M("getTranslateX", "()I", javax_microedition_lcdui_Graphics_getTranslateX__),
	M("getTranslateY", "()I", javax_microedition_lcdui_Graphics_getTranslateY__),
	M("translate", "(II)V", javax_microedition_lcdui_Graphics_translate__II),
	M("setClip", "(IIII)V", javax_microedition_lcdui_Graphics_setClip__IIII),
	M("clipRect", "(IIII)V", javax_microedition_lcdui_Graphics_clipRect__IIII),
	M("drawImage", "(Ljavax/microedition/lcdui/Image;III)V", javax_microedition_lcdui_Graphics_drawImage__Ljavax_microedition_lcdui_Image_2III),
	M("drawString", "(Ljava/lang/String;III)V", javax_microedition_lcdui_Graphics_drawString__Ljava_lang_String_2III),
	M("drawChar", "(CIII)V", javax_microedition_lcdui_Graphics_drawChar__CIII),
	M("drawRegion", "(Ljavax/microedition/lcdui/Image;IIIIIIII)V",
		javax_microedition_lcdui_Graphics_drawRegion__Ljavax_microedition_lcdui_Image_2IIIIIIII),
};
static const uint16_t graphics_refs[] = {
	offsetof(struct javax_microedition_lcdui_Graphics, font), offsetof(struct javax_microedition_lcdui_Graphics, owner)};

RtClass javax_microedition_lcdui_Graphics__class = {
	.name = "javax/microedition/lcdui/Graphics", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Graphics), .refs = graphics_refs, .nrefs = 2,
	.methods = graphics_methods, .nmethods = sizeof(graphics_methods) / sizeof(graphics_methods[0]), .init_state = RT_INIT_DONE,
};
