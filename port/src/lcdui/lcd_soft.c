/*
 * lcd_soft.c - the PC "yes" and "no" keys (Enter and left click, Backspace and right click; docs/LCDUI.md, section 4).
 * A full-screen game draws its own soft key labels, so the engine learns which ones are on screen from the labels it
 * reads: Command.getLabel while a frame is drawn. A positive command (SCREEN, OK, HELP, ITEM) goes on the left soft
 * key, a negative one (BACK, CANCEL, STOP, EXIT) on the right one, as Nokia phones place them; an empty label shows
 * nothing to press and does not count.
 *   yes: the left soft key (-6) when the last presented frame shows a positive command label, else select (-5, FIRE)
 *   no:  the right soft key (-7), always
 * Why: menus accept both FIRE and the left soft key, some screens only the soft key (the sound question of Tower Bloxx),
 * and the game itself only FIRE (dropping a block), with no left label on screen.
 * Reliability: certain for Tower Bloxx (class_12.method_206 places the commands by type, method_208 draws their
 * labels with getLabel; research/mouse/README.md); for other games it holds when they draw labels the same way.
 */
#include "lcdui.h"

static int drawing_left;  /* a positive command label was read since the last presented frame */
static int shown_left;    /* the last presented frame shows one */

int lcd_soft_positive(jint type)
{
	return type == 1 || type == 4 || type == 5 || type == 8; /* Command.SCREEN, OK, HELP, ITEM */
}

void lcd_soft_label_read(jint type, jint length)
{
	if (lcd_soft_positive(type) && length > 0) /* an empty label shows nothing to press */
		drawing_left = 1;
}

void lcd_soft_frame_presented(void)
{
	shown_left = drawing_left;
	drawing_left = 0;
}

int lcd_soft_yes_key(void) { return shown_left ? LCD_KEY_SOFT1 : LCD_KEY_SELECT; }

int lcd_soft_no_key(void) { return LCD_KEY_SOFT2; }

/* The phone key of a key event: LCD_KEY_YES is decided when pressed and kept until released, so repeat and release
 * reach the game as the same key even if the press changed the screen. */
int lcd_soft_key(int type, int key)
{
	static int yes_held; /* key given by the yes key that is down, 0 if it is up */
	int k;
	if (key != LCD_KEY_YES)
		return key;
	if (type == LCD_EV_PRESS || !yes_held)
		yes_held = lcd_soft_yes_key();
	k = yes_held;
	if (type == LCD_EV_RELEASE)
		yes_held = 0;
	return k;
}
