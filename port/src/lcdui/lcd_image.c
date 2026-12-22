/*
 * lcd_image.c - javax.microedition.lcdui.Image: immutable images from PNG data (byte array or resource of the
 * JAR) with HD pixels (lcd_hd.c), mutable images (createImage(w, h), white, with getGraphics) and their sizes.
 * Pixels live in a C buffer freed by the class finalizer when the GC frees the image.
 * Source: MIDP 2.0 Image (IllegalArgumentException for bad data or sizes, IOException for a missing resource,
 * IllegalStateException for getGraphics of an immutable image). Reliability: certain.
 */
#include "lcdui.h"

#include <stdlib.h>
#include <string.h>

#define IMG LCD_IMG
#define M(n, d, f) {n, d, (RtFn)f}

static void image_finalize(jref self) { lcd_surface_free(&IMG(self)->surf); }

static jref from_png(const uint8_t *p, size_t len)
{
	LcdSurface s;
	if (lcd_hd_image(p, len, &s) != 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "image data is not a supported PNG");
		return NULL;
	}
	jref img = rt_new(&javax_microedition_lcdui_Image__class);
	IMG(img)->width = s.w;
	IMG(img)->height = s.h;
	IMG(img)->surf = s;
	return img;
}

jref javax_microedition_lcdui_Image_createImage___3BII(jref data, jint off, jint len)
{
	if (rt_nchk(data))
		return NULL;
	if (off < 0 || len < 0 || off > RT_ALEN(data) - len) {
		rt_throw_new(&java_lang_ArrayIndexOutOfBoundsException__class, "image data range");
		return NULL;
	}
	return from_png(RT_ADATA(data, uint8_t) + off, (size_t)len);
}

jref javax_microedition_lcdui_Image_createImage__Ljava_lang_String_2(jref name)
{
	if (rt_nchk(name))
		return NULL;
	char *n = rt_string_to_utf8(name);
	size_t size = 0;
	uint8_t *d = rt_resource_bytes(n, &size);
	free(n);
	if (!d) {
		rt_throw_new(&java_io_IOException__class, "image resource not found");
		return NULL;
	}
	jref img = from_png(d, size);
	free(d);
	return img;
}

jref lcd_image_mutable(jint w, jint h, uint32_t argb)
{
	if (w <= 0 || h <= 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "image size");
		return NULL;
	}
	LcdSurface s;
	if (lcd_surface_alloc(&s, w, h, lcd_cfg.scale, argb) != 0) {
		rt_throw_new(&java_lang_OutOfMemoryError__class, "image pixels");
		return NULL;
	}
	jref img = rt_new(&javax_microedition_lcdui_Image__class);
	IMG(img)->width = w;
	IMG(img)->height = h;
	IMG(img)->mutable_ = 1;
	IMG(img)->surf = s;
	return img;
}

jref javax_microedition_lcdui_Image_createImage__II(jint w, jint h) { return lcd_image_mutable(w, h, 0xFFFFFFFFu); }

jref javax_microedition_lcdui_Image_getGraphics__(jref self)
{
	if (!IMG(self)->mutable_) {
		rt_throw_new(&java_lang_IllegalStateException__class, "immutable image");
		return NULL;
	}
	return lcd_graphics_new(&IMG(self)->surf, self);
}

jint javax_microedition_lcdui_Image_getWidth__(jref self) { return IMG(self)->width; }
jint javax_microedition_lcdui_Image_getHeight__(jref self) { return IMG(self)->height; }
jint javax_microedition_lcdui_Image_isMutable__(jref self) { return IMG(self)->mutable_; }

static const RtMethod image_methods[] = {
	M("getWidth", "()I", javax_microedition_lcdui_Image_getWidth__),
	M("getHeight", "()I", javax_microedition_lcdui_Image_getHeight__),
	M("isMutable", "()Z", javax_microedition_lcdui_Image_isMutable__),
	M("getGraphics", "()Ljavax/microedition/lcdui/Graphics;", javax_microedition_lcdui_Image_getGraphics__),
	M("getRGB", "([IIIIIII)V", javax_microedition_lcdui_Image_getRGB___3IIIIIII),
};

RtClass javax_microedition_lcdui_Image__class = {
	.name = "javax/microedition/lcdui/Image", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Image), .methods = image_methods,
	.nmethods = sizeof(image_methods) / sizeof(image_methods[0]), .init_state = RT_INIT_DONE, .finalize = image_finalize,
};
