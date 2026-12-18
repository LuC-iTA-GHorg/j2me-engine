/*
 * stub_graphics.c - STUB of javax.microedition.lcdui.Graphics and Image: drawing calls do nothing (the clip,
 * colour, font and stroke are remembered); Image.createImage reads the size from the PNG IHDR chunk.
 * To be replaced by the real lcdui module. Source: MIDP 2.0 API; PNG specification (IHDR). Reliability: stub.
 */
#include "midp.h"

extern RtClass javax_microedition_lcdui_Graphics__class, javax_microedition_lcdui_Image__class;

#define GR(o) ((struct javax_microedition_lcdui_Graphics *)(o))
#define IMG(o) ((struct javax_microedition_lcdui_Image *)(o))
#define M(n, d, f) {n, d, (RtFn)f}
#define NOP4(name) \
	void javax_microedition_lcdui_Graphics_##name##__IIII(jref g, jint a, jint b, jint c, jint d) { (void)g, (void)a, (void)b, (void)c, (void)d; }

NOP4(fillRect)
NOP4(drawRect)
NOP4(drawLine)

void javax_microedition_lcdui_Graphics_setColor__I(jref g, jint rgb) { GR(g)->color = rgb & 0xFFFFFF; }
void javax_microedition_lcdui_Graphics_setColor__III(jref g, jint r, jint gr, jint b) { GR(g)->color = (r & 255) << 16 | (gr & 255) << 8 | (b & 255); }
void javax_microedition_lcdui_Graphics_setFont__Ljavax_microedition_lcdui_Font_2(jref g, jref f) { GR(g)->font = f; }
void javax_microedition_lcdui_Graphics_setStrokeStyle__I(jref g, jint s) { GR(g)->stroke = s; }
jint javax_microedition_lcdui_Graphics_getClipX__(jref g) { return GR(g)->cx; }
jint javax_microedition_lcdui_Graphics_getClipY__(jref g) { return GR(g)->cy; }
jint javax_microedition_lcdui_Graphics_getClipWidth__(jref g) { return GR(g)->cw; }
jint javax_microedition_lcdui_Graphics_getClipHeight__(jref g) { return GR(g)->ch; }

void javax_microedition_lcdui_Graphics_setClip__IIII(jref g, jint x, jint y, jint w, jint h)
{
	GR(g)->cx = x;
	GR(g)->cy = y;
	GR(g)->cw = w;
	GR(g)->ch = h;
}

void javax_microedition_lcdui_Graphics_drawImage__Ljavax_microedition_lcdui_Image_2III(jref g, jref img, jint x, jint y, jint anchor)
{
	(void)g, (void)x, (void)y, (void)anchor;
	rt_nchk(img);
}

void javax_microedition_lcdui_Graphics_drawString__Ljava_lang_String_2III(jref g, jref s, jint x, jint y, jint anchor)
{
	(void)g, (void)x, (void)y, (void)anchor;
	rt_nchk(s);
}

static const RtMethod graphics_methods[] = {
	M("fillRect", "(IIII)V", javax_microedition_lcdui_Graphics_fillRect__IIII),
	M("drawRect", "(IIII)V", javax_microedition_lcdui_Graphics_drawRect__IIII),
	M("drawLine", "(IIII)V", javax_microedition_lcdui_Graphics_drawLine__IIII),
	M("setColor", "(I)V", javax_microedition_lcdui_Graphics_setColor__I),
	M("setColor", "(III)V", javax_microedition_lcdui_Graphics_setColor__III),
	M("setFont", "(Ljavax/microedition/lcdui/Font;)V", javax_microedition_lcdui_Graphics_setFont__Ljavax_microedition_lcdui_Font_2),
	M("setStrokeStyle", "(I)V", javax_microedition_lcdui_Graphics_setStrokeStyle__I),
	M("getClipX", "()I", javax_microedition_lcdui_Graphics_getClipX__),
	M("getClipY", "()I", javax_microedition_lcdui_Graphics_getClipY__),
	M("getClipWidth", "()I", javax_microedition_lcdui_Graphics_getClipWidth__),
	M("getClipHeight", "()I", javax_microedition_lcdui_Graphics_getClipHeight__),
	M("setClip", "(IIII)V", javax_microedition_lcdui_Graphics_setClip__IIII),
	M("drawImage", "(Ljavax/microedition/lcdui/Image;III)V", javax_microedition_lcdui_Graphics_drawImage__Ljavax_microedition_lcdui_Image_2III),
	M("drawString", "(Ljava/lang/String;III)V", javax_microedition_lcdui_Graphics_drawString__Ljava_lang_String_2III),
};
static const uint16_t graphics_refs[] = {offsetof(struct javax_microedition_lcdui_Graphics, font)};

RtClass javax_microedition_lcdui_Graphics__class = {
	.name = "javax/microedition/lcdui/Graphics", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Graphics), .refs = graphics_refs, .nrefs = 1,
	.methods = graphics_methods, .nmethods = sizeof(graphics_methods) / sizeof(graphics_methods[0]), .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Image */

static jint be32(const uint8_t *p)
{
	return (jint)((uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]);
}

jref javax_microedition_lcdui_Image_createImage___3BII(jref data, jint off, jint len)
{
	if (rt_nchk(data))
		return NULL;
	if (off < 0 || len < 24 || off > RT_ALEN(data) - len) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "image data");
		return NULL;
	}
	const uint8_t *p = RT_ADATA(data, uint8_t) + off;
	jref img = rt_new(&javax_microedition_lcdui_Image__class);
	IMG(img)->width = be32(p + 16);
	IMG(img)->height = be32(p + 20);
	return img;
}

jref javax_microedition_lcdui_Image_createImage__II(jint w, jint h)
{
	jref img = rt_new(&javax_microedition_lcdui_Image__class);
	IMG(img)->width = w;
	IMG(img)->height = h;
	return img;
}

jint javax_microedition_lcdui_Image_getWidth__(jref self) { return IMG(self)->width; }
jint javax_microedition_lcdui_Image_getHeight__(jref self) { return IMG(self)->height; }

static const RtMethod image_methods[] = {
	M("getWidth", "()I", javax_microedition_lcdui_Image_getWidth__),
	M("getHeight", "()I", javax_microedition_lcdui_Image_getHeight__),
};

RtClass javax_microedition_lcdui_Image__class = {
	.name = "javax/microedition/lcdui/Image", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Image), .methods = image_methods, .nmethods = 2, .init_state = RT_INIT_DONE,
};
