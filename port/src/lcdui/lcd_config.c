/*
 * lcd_config.c - options of the lcdui module, read from the command line through rt_option ("--name value"):
 *   --screen WxH        logical screen size reported to the game (default: Nokia-MIDlet-Original-Display-Size of the
 *                      manifest, else GAME_SCREEN of the build, else 240x320)
 *   --hd-scale 1|2|4    pixels per logical pixel of the drawing target (default 4: Scale4x images; 2: Scale2x)
 *   --window-scale N    initial window size in multiples of the logical size (default 2, 4 for a screen up to 160 high)
 *   --fullscreen 0|1    start in full screen (F11 toggles; default 0)
 *   --hidden 0|1|2      1: no visible window; 2: minimized and not activated (tests of the real window); default 0
 *   --fps N             frames presented per second at most (default 60)
 *   --hd <folder>       folder of HD replacement images (default none)
 *   --scale2x 0|1       images without an HD file are enlarged with Scale2x (1, default) or copied (0)
 *   --mouse 0|1        1: the mouse acts as phone keys (lcd_mouse.c; default) or, on a touch Canvas, its left button as the
 *                      pointer (lcd_pointer.c); 0: ignored
 *   --letter-keys 0|1  1: the letters A-Z are the phone keys of the E.161 keypad (ABC=2 ... WXYZ=9; default), 0: ignored
 *   --script <file>     test script of timed keys and screenshots (lcd_script.c)
 * Paths come only from the command line (a launcher reads them from its settings), never from the code.
 * Reliability: certain (own design).
 */
#include "lcdui.h"
#include "jio.h"
#include "manifest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Screen of a game that no manifest attribute gives: GAME_SCREEN of the build of the port ("WxH"). */
#ifndef LCD_GAME_SCREEN
#define LCD_GAME_SCREEN "240x320"
#endif

LcdConfig lcd_cfg = {240, 320, 4, 2, 0, 0, 60, 1, 1, 1, NULL, NULL};

/* Reads an integer option within [lo, hi]; returns -1 on a bad value. */
static int int_option(const char *name, int *out, int lo, int hi)
{
	const char *v = rt_option(name);
	if (!v)
		return 0;
	char *end;
	long n = strtol(v, &end, 10);
	if (*end || n < lo || n > hi) {
		fprintf(stderr, "lcdui: --%s must be a number from %d to %d\n", name, lo, hi);
		return -1;
	}
	*out = (int)n;
	return 0;
}

/* Sets the logical screen size from "W<sep>H"; returns 0 if the text is no valid size. */
static int set_screen(const char *text, char sep)
{
	int w, h;
	char mid, extra;
	if (sscanf(text, "%d %c %d %c", &w, &mid, &h, &extra) != 3 || mid != sep || w < 16 || h < 16 || w > 2048 || h > 2048)
		return 0;
	lcd_cfg.width = w;
	lcd_cfg.height = h;
	return 1;
}

/* Nokia-MIDlet-Original-Display-Size "W,H": the screen a game with a fixed layout was drawn for. A phone with a larger
 * screen enlarges it (to Nokia-MIDlet-Target-Display-Size), as the window does here. Reliability: probable, no Nokia document
 * at hand; the one known game with the attribute draws exactly that size (constants in its bytecode). */
static void screen_from_manifest(void)
{
	char text[32];
	size_t size = 0;
	set_screen(LCD_GAME_SCREEN, 'x');
	char *m = (char *)rt_resource_bytes("META-INF/MANIFEST.MF", &size);
	if (m && manifest_value(m, size, "Nokia-MIDlet-Original-Display-Size", text, sizeof text) > 0)
		set_screen(text, ',');
	free(m);
}

static int screen_option(void)
{
	const char *v = rt_option("screen");
	if (!v)
		return screen_from_manifest(), 0;
	if (!set_screen(v, 'x')) {
		fprintf(stderr, "lcdui: --screen must be WIDTHxHEIGHT, for example 240x320\n");
		return -1;
	}
	return 0;
}

/* The window of a small screen starts larger: the largest even multiple of the screen up to 640 pixels high, at least 2. */
static int window_scale_option(void)
{
	int n = 640 / lcd_cfg.height / 2 * 2;
	lcd_cfg.window_scale = n < 2 ? 2 : n > 16 ? 16 : n;
	return int_option("window-scale", &lcd_cfg.window_scale, 1, 16);
}

/* --hd-scale: 1, 2 or 4 (powers of 2, so that images get Scale2x once or twice). */
static int hd_scale_option(void)
{
	if (int_option("hd-scale", &lcd_cfg.scale, 1, 4) != 0)
		return -1;
	if (lcd_cfg.scale == 3) {
		fprintf(stderr, "lcdui: --hd-scale must be 1, 2 or 4\n");
		return -1;
	}
	return 0;
}

int lcd_config_load(void)
{
	if (screen_option() || hd_scale_option() || window_scale_option()
		|| int_option("fullscreen", &lcd_cfg.fullscreen, 0, 1) || int_option("hidden", &lcd_cfg.hidden, 0, 2)
		|| int_option("fps", &lcd_cfg.fps, 1, 1000) || int_option("scale2x", &lcd_cfg.scale2x, 0, 1)
		|| int_option("mouse", &lcd_cfg.mouse, 0, 1) || int_option("letter-keys", &lcd_cfg.letter_keys, 0, 1))
		return -1;
	lcd_cfg.hd_dir = rt_option("hd");
	lcd_cfg.script = rt_option("script");
	if (lcd_cfg.hd_dir && !*lcd_cfg.hd_dir)
		lcd_cfg.hd_dir = NULL;
	return 0;
}
