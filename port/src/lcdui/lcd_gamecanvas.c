/*
 * lcd_gamecanvas.c - javax.microedition.lcdui.game.GameCanvas: a Canvas with an off-screen buffer.
 * The buffer is a mutable Image of the logical screen size, white at the start. getGraphics returns a new Graphics
 * on it at every call; flushGraphics copies the buffer (or a rectangle of it) to the screen surface and asks the
 * loop to present it, only while the canvas is shown; the default paint draws the buffer at (0, 0). With
 * GameCanvas(true) the game keys are not delivered to the key methods (lcd_loop.c, lcd_key_event).
 * Not provided: getKeyStates (no game so far calls it).
 * Source: MIDP 2.0 GameCanvas (constructor, getGraphics, flushGraphics, flushGraphics(x, y, w, h), paint).
 * Reliability: certain.
 */
#include "lcdui.h"

#include <string.h>

#define M(n, d, f) {n, d, (RtFn)f}
#define GCV(o) ((struct javax_microedition_lcdui_game_GameCanvas *)(o))

jref javax_microedition_lcdui_Image_createImage__II(jint w, jint h);

void javax_microedition_lcdui_game_GameCanvas__init__Z(jref self, jint suppress)
{
	RT_NATIVE_FRAME(F, r, 1, "GameCanvas.<init>");
	r[0] = self;
	jref img = javax_microedition_lcdui_Image_createImage__II(lcd_cfg.width, lcd_cfg.height);
	if (!rt_exc) {
		GCV(r[0])->buffer = img;
		GCV(r[0])->suppress_keys = suppress;
	}
	rt_leave(&F);
}

jref javax_microedition_lcdui_game_GameCanvas_getGraphics__(jref self)
{
	jref img = GCV(self)->buffer;
	return lcd_graphics_new(&LCD_IMG(img)->surf, img);
}

/* Copies the rectangle (logical pixels) of the buffer to the screen surface, clipped to both. */
static void flush(jref self, jint x, jint y, jint w, jint h)
{
	const LcdSurface *src = &LCD_IMG(GCV(self)->buffer)->surf;
	if (!((struct javax_microedition_lcdui_Displayable *)self)->shown || w <= 0 || h <= 0)
		return;
	int x0 = x > 0 ? x : 0, y0 = y > 0 ? y : 0;
	int x1 = x + w, y1 = y + h;
	if (x1 > src->w) x1 = src->w;
	if (y1 > src->h) y1 = src->h;
	if (x1 > lcd_screen.w) x1 = lcd_screen.w;
	if (y1 > lcd_screen.h) y1 = lcd_screen.h;
	if (x0 >= x1 || y0 >= y1)
		return;
	int s = lcd_screen.scale, n = (x1 - x0) * s;
	for (int row = y0 * s; row < y1 * s; row++) {
		const uint32_t *from = src->px + (size_t)row * (size_t)(src->w * s) + (size_t)(x0 * s);
		uint32_t *to = lcd_screen.px + (size_t)row * (size_t)(lcd_screen.w * s) + (size_t)(x0 * s);
		memcpy(to, from, (size_t)n * sizeof(uint32_t));
	}
	lcd_flushed(self);
}

void javax_microedition_lcdui_game_GameCanvas_flushGraphics__(jref self)
{
	flush(self, 0, 0, lcd_cfg.width, lcd_cfg.height);
}

void javax_microedition_lcdui_game_GameCanvas_flushGraphics__IIII(jref self, jint x, jint y, jint w, jint h)
{
	flush(self, x, y, w, h);
}

void javax_microedition_lcdui_game_GameCanvas_paint__Ljavax_microedition_lcdui_Graphics_2(jref self, jref g)
{
	if (rt_nchk(g))
		return;
	LcdClip c;
	lcd_graphics_clip(g, &c);
	const LcdSurface *src = &LCD_IMG(GCV(self)->buffer)->surf;
	lcd_blit(LCD_GR(g)->target, &c, src, 0, 0, src->w, src->h, LCD_GR(g)->tx, LCD_GR(g)->ty);
}

static const RtMethod gamecanvas_methods[] = {
	M("getGraphics", "()Ljavax/microedition/lcdui/Graphics;", javax_microedition_lcdui_game_GameCanvas_getGraphics__),
	M("flushGraphics", "()V", javax_microedition_lcdui_game_GameCanvas_flushGraphics__),
	M("flushGraphics", "(IIII)V", javax_microedition_lcdui_game_GameCanvas_flushGraphics__IIII),
	M("paint", "(Ljavax/microedition/lcdui/Graphics;)V", javax_microedition_lcdui_game_GameCanvas_paint__Ljavax_microedition_lcdui_Graphics_2),
};
static const uint16_t gamecanvas_refs[] = {offsetof(struct javax_microedition_lcdui_game_GameCanvas, buffer)};

RtClass javax_microedition_lcdui_game_GameCanvas__class = {
	.name = "javax/microedition/lcdui/game/GameCanvas", .super = &javax_microedition_lcdui_Canvas__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT, .size = sizeof(struct javax_microedition_lcdui_game_GameCanvas),
	.refs = gamecanvas_refs, .nrefs = 1, .methods = gamecanvas_methods,
	.nmethods = sizeof(gamecanvas_methods) / sizeof(gamecanvas_methods[0]), .init_state = RT_INIT_DONE,
};
