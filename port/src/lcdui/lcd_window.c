/*
 * lcd_window.c - the SDL2 window: a streaming texture with the screen surface (lcd_screen, at the HD scale),
 * shown at the largest integer multiple of the logical screen size that fits the window (black bars around),
 * F11 between window and full screen (desktop resolution), the SDL events turned into phone key and pointer events,
 * and window positions turned into logical pixels and back (mouse pointer, clicks of the test scripts).
 * When the integer factor is not a multiple of the HD scale (factor 3 of a 2x target, 2 or 3 of a 4x target) the
 * texture is filtered linearly, otherwise pixels are copied (nearest): a 4x target shown smaller is averaged down,
 * which smooths the edges of fills, lines and enlarged images. Reliability: certain (own design, SDL 2.0.12+ API).
 */
#include "lcdui.h"
#include "jio.h"
#include "manifest.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static int fullscreen;

/* Window title: MIDlet-Name of the JAR manifest, or a generic one. */
static void read_title(char *out, size_t cap)
{
	size_t size = 0;
	char *m = (char *)rt_resource_bytes("META-INF/MANIFEST.MF", &size);
	if (!m || manifest_value(m, size, "MIDlet-Name", out, cap) <= 0)
		snprintf(out, cap, "J2ME");
	free(m);
}

int lcd_window_open(void)
{
	char title[128];
	int tw = lcd_cfg.width * lcd_cfg.scale, th = lcd_cfg.height * lcd_cfg.scale;
	Uint32 flags = SDL_WINDOW_RESIZABLE | (lcd_cfg.hidden == 1 ? SDL_WINDOW_HIDDEN : lcd_cfg.hidden == 2 ? SDL_WINDOW_MINIMIZED : 0);
	if (lcd_cfg.hidden == 2)
		SDL_SetHint(SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN, "1");
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
		fprintf(stderr, "lcdui: SDL_Init: %s\n", SDL_GetError());
		return -1;
	}
	read_title(title, sizeof title);
	win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, lcd_cfg.width * lcd_cfg.window_scale,
		lcd_cfg.height * lcd_cfg.window_scale, flags);
	ren = win ? SDL_CreateRenderer(win, -1, 0) : NULL;
	tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, tw, th) : NULL;
	if (!tex) {
		fprintf(stderr, "lcdui: cannot open the window: %s\n", SDL_GetError());
		return -1;
	}
	SDL_SetWindowMinimumSize(win, lcd_cfg.width, lcd_cfg.height);
	lcd_window_icon(win);
	if (lcd_cfg.fullscreen)
		lcd_window_toggle_fullscreen();
	return 0;
}

void lcd_window_close(void)
{
	if (tex)
		SDL_DestroyTexture(tex);
	if (ren)
		SDL_DestroyRenderer(ren);
	if (win)
		SDL_DestroyWindow(win);
	tex = NULL;
	ren = NULL;
	win = NULL;
	SDL_Quit();
}

void lcd_window_toggle_fullscreen(void)
{
	fullscreen = !fullscreen;
	SDL_SetWindowFullscreen(win, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

/* Where the screen sits in the renderer output: integer zoom k, centred. Returns 0 without a window. */
static int layout(SDL_Rect *dst, int *k_out)
{
	int ow = 0, oh = 0, w = lcd_cfg.width, h = lcd_cfg.height;
	if (!ren)
		return 0;
	SDL_GetRendererOutputSize(ren, &ow, &oh);
	int k = ow / w < oh / h ? ow / w : oh / h;
	if (k < 1)
		k = 1;
	dst->x = (ow - w * k) / 2;
	dst->y = (oh - h * k) / 2;
	dst->w = w * k;
	dst->h = h * k;
	*k_out = k;
	return 1;
}

int lcd_window_to_logical(int wx, int wy, int *x, int *y)
{
	SDL_Rect d;
	int k, ww = 0, wh = 0, ow = 0, oh = 0;
	*x = *y = 0;
	if (!layout(&d, &k))
		return 0;
	SDL_GetWindowSize(win, &ww, &wh); /* mouse coordinates are in window units, the output in pixels */
	SDL_GetRendererOutputSize(ren, &ow, &oh);
	if (ww <= 0 || wh <= 0)
		return 0;
	int px = (int)((long long)wx * ow / ww) - d.x, py = (int)((long long)wy * oh / wh) - d.y;
	int inside = px >= 0 && py >= 0 && px < d.w && py < d.h;
	*x = px < 0 ? 0 : px >= d.w ? lcd_cfg.width - 1 : px / k;
	*y = py < 0 ? 0 : py >= d.h ? lcd_cfg.height - 1 : py / k;
	return inside;
}

int lcd_window_from_logical(int x, int y, int *wx, int *wy)
{
	SDL_Rect d;
	int k, ww = 0, wh = 0, ow = 0, oh = 0;
	if (!layout(&d, &k))
		return 0;
	SDL_GetWindowSize(win, &ww, &wh);
	SDL_GetRendererOutputSize(ren, &ow, &oh);
	*wx = (int)((long long)(d.x + x * k + k / 2) * ww / ow);
	*wy = (int)((long long)(d.y + y * k + k / 2) * wh / oh);
	return 1;
}

void lcd_window_present(void)
{
	SDL_Rect dst;
	int k;
	if (!tex || !layout(&dst, &k))
		return;
	SDL_UpdateTexture(tex, NULL, lcd_screen.px, lcd_screen.w * lcd_screen.scale * (int)sizeof(uint32_t));
	SDL_SetTextureScaleMode(tex, k % lcd_cfg.scale == 0 ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
	SDL_RenderClear(ren);
	SDL_RenderCopy(ren, tex, NULL, &dst);
	SDL_RenderPresent(ren);
}
static int key_event(const SDL_KeyboardEvent *k, LcdEvent *ev)
{
	if (k->type == SDL_KEYDOWN && k->keysym.sym == SDLK_F11) {
		if (!k->repeat)
			lcd_window_toggle_fullscreen();
		return 0;
	}
	ev->key = lcd_key_from_sdl(k->keysym.sym);
	if (!ev->key)
		return 0;
	ev->type = k->type == SDL_KEYUP ? LCD_EV_RELEASE : k->repeat ? LCD_EV_REPEAT : LCD_EV_PRESS;
	return 1;
}

int lcd_window_poll(LcdEvent *ev)
{
	SDL_Event e;
	if (lcd_mouse_pending(ev))
		return 1;
	while (SDL_PollEvent(&e)) {
		ev->key = 0;
		switch (e.type) {
		case SDL_QUIT:
			ev->type = LCD_EV_QUIT;
			return 1;
		case SDL_KEYDOWN:
		case SDL_KEYUP:
			if (key_event(&e.key, ev))
				return 1;
			break;
		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
		case SDL_MOUSEMOTION:
		case SDL_MOUSEWHEEL:
			if (lcd_mouse_event(&e, ev))
				return 1;
			break;
		case SDL_WINDOWEVENT:
			if (e.window.event == SDL_WINDOWEVENT_MINIMIZED || e.window.event == SDL_WINDOWEVENT_RESTORED) {
				ev->type = e.window.event == SDL_WINDOWEVENT_MINIMIZED ? LCD_EV_HIDE : LCD_EV_SHOW;
				return 1;
			}
			break;
		default:
			break;
		}
	}
	return 0;
}
