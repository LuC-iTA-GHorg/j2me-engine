/*
 * lcd_mouse.c - the mouse as the yes and no keys of a phone (docs/LCDUI.md, section 4). Every mouse action becomes
 * key events, so the game stays as the bytecode defines it, and where the pointer is does not matter (black bars
 * included); the only exception is the left button on a Canvas that takes pointer events (lcd_pointer.c).
 *   left click  -> yes: the left soft key (-6) when the screen shows a positive command label, else select (-5, FIRE),
 *                  which drops the block in the game (lcd_soft.c)
 *   right click -> no: the right soft key (-7), Back in menus and the pause of the game
 *   wheel up / down -> up / down arrow (-1 / -2)
 * Press and release are real: the key is decided and pressed when the button goes down and released when it goes up.
 * Reliability: certain for the key codes (Tower Bloxx, research/mouse/README.md); the mapping itself is own design.
 */
#include "lcdui.h"

#include <SDL.h>

static int held[2];        /* key pressed by the left and by the right button, 0 if up */
static int pending_release; /* wheel: the release that follows the press just delivered */

static int button_event(const SDL_MouseButtonEvent *b, LcdEvent *ev)
{
	int i = b->button == SDL_BUTTON_LEFT ? 0 : b->button == SDL_BUTTON_RIGHT ? 1 : -1;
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
	if (held[i])
		return 0;
	held[i] = i == 0 ? lcd_soft_yes_key() : lcd_soft_no_key();
	ev->type = LCD_EV_PRESS;
	ev->key = held[i];
	return 1;
}

int lcd_mouse_event(const void *sdl_event, LcdEvent *ev)
{
	const SDL_Event *e = (const SDL_Event *)sdl_event;
	if (!lcd_cfg.mouse)
		return 0;
	if (lcd_pointer_owns(e))
		return lcd_pointer_event(e, ev);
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
