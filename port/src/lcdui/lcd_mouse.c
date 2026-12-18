/*
 * lcd_mouse.c - the mouse as a phone keypad (docs/LCDUI.md, section 4). The game never sees a pointer: every
 * mouse action becomes the key events of a phone, so the game stays as the bytecode defines it.
 *   left click, bottom middle or anywhere above the soft key strip -> select (-5, FIRE): drops the block, confirms
 *   left click in the strip, left third  -> left soft key (-6)        right click -> right soft key (-7)
 *   left click in the strip, right third -> right soft key (-7)       wheel up / down -> up / down arrow (-1 / -2)
 * The strip is the band at the bottom where the game draws the soft key labels (class_12.method_208: a bold small
 * font of height + 6 pixels, label at the left corner and at the right corner). Press and release are real: the key is
 * pressed when the button goes down and released when it goes up, whatever the position of the release.
 * Reliability: certain for the key codes and the strip (decompiled class_12); the mapping itself is own design.
 */
#include "lcdui.h"

#include <SDL.h>

enum { STRIP_HEIGHT = 24 }; /* logical pixels: height of the small bold font (18) + 2 + 4 at 240x320 */

static int held[2];        /* key pressed by the left and by the right button, 0 if up */
static int pending_release; /* wheel: the release that follows the press just delivered */

int lcd_mouse_key(int x, int y, int right_button)
{
	if (right_button)
		return LCD_KEY_SOFT2;
	if (y >= lcd_cfg.height - STRIP_HEIGHT) {
		if (x < lcd_cfg.width / 3)
			return LCD_KEY_SOFT1;
		if (x >= lcd_cfg.width - lcd_cfg.width / 3)
			return LCD_KEY_SOFT2;
	}
	return LCD_KEY_SELECT;
}

static int button_event(const SDL_MouseButtonEvent *b, LcdEvent *ev)
{
	int i = b->button == SDL_BUTTON_LEFT ? 0 : b->button == SDL_BUTTON_RIGHT ? 1 : -1, x, y;
	if (i < 0)
		return 0;
	if (b->type == SDL_MOUSEBUTTONUP) {
		if (!held[i])
			return 0;
		ev->type = LCD_EV_RELEASE;
		ev->key = held[i];
		held[i] = 0;
		return 1;
	}
	if (held[i] || !lcd_window_to_logical(b->x, b->y, &x, &y))
		return 0;
	held[i] = lcd_mouse_key(x, y, i);
	ev->type = LCD_EV_PRESS;
	ev->key = held[i];
	return 1;
}

int lcd_mouse_event(const void *sdl_event, LcdEvent *ev)
{
	const SDL_Event *e = (const SDL_Event *)sdl_event;
	if (!lcd_cfg.mouse)
		return 0;
	if (e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP)
		return button_event(&e->button, ev);
	if (e->type == SDL_MOUSEWHEEL && e->wheel.y != 0) {
		int up = (e->wheel.y > 0) == (e->wheel.direction == SDL_MOUSEWHEEL_NORMAL);
		pending_release = up ? LCD_KEY_UP : LCD_KEY_DOWN;
		ev->type = LCD_EV_PRESS;
		ev->key = pending_release;
		return 1;
	}
	return 0;
}

int lcd_mouse_pending(LcdEvent *ev)
{
	if (!pending_release)
		return 0;
	ev->type = LCD_EV_RELEASE;
	ev->key = pending_release;
	pending_release = 0;
	return 1;
}
