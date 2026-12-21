/*
 * lcd_pointer.c - the left mouse button as the pointer of a touch screen (docs/LCDUI.md, section 4). It applies only
 * while the current Canvas takes pointer events, that is when the class of the game overrides pointerPressed,
 * pointerReleased or pointerDragged (lcd_canvas_wants_pointer); every other Canvas keeps the mouse as the yes and no
 * keys of lcd_mouse.c, and the right button and the wheel stay keys in both cases (touch phones keep their keys).
 *   left button down on the screen -> pointerPressed(x, y)     (down on the black bars: nothing)
 *   moving with the button down    -> pointerDragged(x, y)     (outside the screen: the nearest pixel of it)
 *   left button up                 -> pointerReleased(x, y)    (likewise)
 * x and y are logical pixels of the screen, whatever the window size and zoom. A press decides: the drag and the
 * release that follow go to the pointer even if the current Canvas changes meanwhile, so no press is left open.
 * Source: MIDP 2.0 Canvas (pointer events, hasPointerEvents, hasPointerMotionEvents). Reliability: certain (own design).
 */
#include "lcdui.h"

#include <SDL.h>

static int down; /* the left button went down as the pointer and is not up yet */

static int current_takes_pointer(void)
{
	jref c = lcd_current();
	return c && rt_is_assignable(c->cls, &javax_microedition_lcdui_Canvas__class) && lcd_canvas_wants_pointer(c);
}

int lcd_pointer_owns(const void *sdl_event)
{
	const SDL_Event *e = (const SDL_Event *)sdl_event;
	if (e->type == SDL_MOUSEMOTION)
		return down;
	if (e->type != SDL_MOUSEBUTTONDOWN && e->type != SDL_MOUSEBUTTONUP)
		return 0;
	if (e->button.button != SDL_BUTTON_LEFT)
		return 0;
	return e->type == SDL_MOUSEBUTTONUP ? down : current_takes_pointer();
}

int lcd_pointer_event(const void *sdl_event, LcdEvent *ev)
{
	const SDL_Event *e = (const SDL_Event *)sdl_event;
	int inside;
	if (e->type == SDL_MOUSEMOTION) {
		lcd_window_to_logical(e->motion.x, e->motion.y, &ev->x, &ev->y);
		ev->type = LCD_EV_POINTER_DRAG;
	} else {
		inside = lcd_window_to_logical(e->button.x, e->button.y, &ev->x, &ev->y);
		if (e->type == SDL_MOUSEBUTTONDOWN && (!inside || down))
			return 0;
		down = e->type == SDL_MOUSEBUTTONDOWN;
		ev->type = down ? LCD_EV_POINTER_PRESS : LCD_EV_POINTER_RELEASE;
	}
	ev->key = 0;
	return 1;
}
