/*
 * lcd_icon.c - icon of the window: the icon that the JAR manifest names (MIDlet-Icon, else MIDlet-1), enlarged to
 * 64 x 64 with Scale2x (icon_image.c) and given to SDL_SetWindowIcon. On Windows the window class may already
 * carry the icon resource of the executable (several sizes, written by j2icon at build time): then that one is
 * kept, because one SDL surface would give Windows a single size to scale. Reliability: certain (MIDP 2.0
 * attributes; GetClassLongPtr(GCLP_HICON) tells whether the class has an icon).
 */
#include "lcdui.h"
#include "icon_image.h"
#include "m3g_png.h"
#include "manifest.h"

#include <SDL.h>
#include <stdlib.h>
#ifdef _WIN32
#include <SDL_syswm.h>
#include <windows.h>
#endif

#define LCD_ICON_SIZE 64

/* Whether the window already has an icon of the executable (Windows only). */
static int has_exe_icon(SDL_Window *w)
{
#ifdef _WIN32
	SDL_SysWMinfo info;
	SDL_VERSION(&info.version);
	if (SDL_GetWindowWMInfo(w, &info) && info.subsystem == SDL_SYSWM_WINDOWS)
		return GetClassLongPtrW(info.info.win.window, GCLP_HICON) != 0;
#else
	(void)w;
#endif
	return 0;
}

void lcd_window_icon(SDL_Window *w)
{
	size_t mfsize = 0, len = 0;
	char entry[256];
	int iw = 0, ih = 0;
	if (has_exe_icon(w))
		return;
	char *mf = (char *)rt_resource_bytes("META-INF/MANIFEST.MF", &mfsize);
	int found = mf && manifest_icon(mf, mfsize, entry, sizeof entry) > 0;
	free(mf);
	uint8_t *png = found ? rt_resource_bytes(entry, &len) : NULL;
	uint8_t *rgba = png ? m3g_png_decode(png, len, &iw, &ih) : NULL;
	uint8_t *icon = rgba ? icon_resize(rgba, iw, ih, LCD_ICON_SIZE) : NULL;
	SDL_Surface *s = icon ? SDL_CreateRGBSurfaceWithFormatFrom(icon, LCD_ICON_SIZE, LCD_ICON_SIZE, 32, LCD_ICON_SIZE * 4,
		SDL_PIXELFORMAT_RGBA32) : NULL;
	if (s) {
		SDL_SetWindowIcon(w, s);
		SDL_FreeSurface(s);
	}
	free(icon);
	free(rgba);
	free(png);
}
