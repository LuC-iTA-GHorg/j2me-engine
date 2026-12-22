/*
 * lcd_keys.c - key codes of the phone (MIDP 2.0 and Nokia), the PC keys that produce them, Canvas.getGameAction
 * and getKeyCode, and the key names of the test script.
 *
 * PC mapping (docs/LCDUI.md): arrows -> Nokia arrows (-1..-4); Enter and keypad Enter -> "yes" (lcd_soft.c: the
 * left soft key when the screen shows a positive command label, else select); Space -> the select key (-5, game
 * action FIRE), because games accept FIRE wherever they accept '5' and a '5' would type a letter in text entry
 * screens; digits of the top row and of the keypad -> '0'..'9'; keypad '*' and '/' -> '*' and '#'; F1 -> left soft
 * key (-6); F2, Esc and Backspace -> right soft key (-7, "no"), where phones put Back, Exit and the delete command of
 * name entry; Delete -> the clear key (-8); letters A-Z -> the digit of the ITU E.161 keypad (ABC=2, DEF=3, GHI=4,
 * JKL=5, MNO=6, PQRS=7, TUV=8, WXYZ=9), so a code typed as a word on a phone works on the PC (--letter-keys 0: off).
 * Source: MIDP 2.0 Canvas (KEY_NUM0..9, KEY_STAR, KEY_POUND, game actions); Nokia UI API (FullCanvas key codes
 * -1..-8). getGameAction returns 0 for keys with no action, as Nokia phones do, instead of throwing.
 * Reliability: certain.
 */
#include "lcdui.h"

#include <SDL.h>
#include <string.h>

enum { UP = 1, LEFT = 2, RIGHT = 5, DOWN = 6, FIRE = 8, GAME_A = 9, GAME_B = 10, GAME_C = 11, GAME_D = 12 };

static const struct { int sdl, key; } pc_keys[] = {
	{SDLK_UP, LCD_KEY_UP}, {SDLK_DOWN, LCD_KEY_DOWN}, {SDLK_LEFT, LCD_KEY_LEFT}, {SDLK_RIGHT, LCD_KEY_RIGHT},
	{SDLK_RETURN, LCD_KEY_YES}, {SDLK_KP_ENTER, LCD_KEY_YES}, {SDLK_SPACE, LCD_KEY_SELECT},
	{SDLK_F1, LCD_KEY_SOFT1}, {SDLK_F2, LCD_KEY_SOFT2}, {SDLK_ESCAPE, LCD_KEY_SOFT2},
	{SDLK_BACKSPACE, LCD_KEY_SOFT2}, {SDLK_DELETE, LCD_KEY_CLEAR},
	{SDLK_KP_MULTIPLY, LCD_KEY_STAR}, {SDLK_ASTERISK, LCD_KEY_STAR}, {SDLK_KP_DIVIDE, LCD_KEY_POUND}, {SDLK_HASH, LCD_KEY_POUND},
	{SDLK_KP_0, '0'}, {SDLK_KP_1, '1'}, {SDLK_KP_2, '2'}, {SDLK_KP_3, '3'}, {SDLK_KP_4, '4'},
	{SDLK_KP_5, '5'}, {SDLK_KP_6, '6'}, {SDLK_KP_7, '7'}, {SDLK_KP_8, '8'}, {SDLK_KP_9, '9'},
};

static const struct { const char *name; int key; } names[] = {
	{"up", LCD_KEY_UP}, {"down", LCD_KEY_DOWN}, {"left", LCD_KEY_LEFT}, {"right", LCD_KEY_RIGHT},
	{"fire", LCD_KEY_SELECT}, {"select", LCD_KEY_SELECT}, {"soft1", LCD_KEY_SOFT1}, {"soft2", LCD_KEY_SOFT2},
	{"clear", LCD_KEY_CLEAR}, {"star", LCD_KEY_STAR}, {"pound", LCD_KEY_POUND}, {"yes", LCD_KEY_YES}, {"no", LCD_KEY_SOFT2},
};

/* ITU E.161: the digit printed on the phone key that carries each letter, a to z. */
static int lcd_letter_key(int ch)
{
	static const char digit[] = "22233344455566677778889999";
	if (ch >= 'A' && ch <= 'Z')
		ch += 'a' - 'A';
	return lcd_cfg.letter_keys && ch >= 'a' && ch <= 'z' ? digit[ch - 'a'] : 0;
}

int lcd_key_from_sdl(int sdl)
{
	if (sdl >= SDLK_0 && sdl <= SDLK_9)
		return '0' + (sdl - SDLK_0);
	if (sdl >= SDLK_a && sdl <= SDLK_z)
		return lcd_letter_key(sdl);
	for (size_t i = 0; i < sizeof pc_keys / sizeof pc_keys[0]; i++)
		if (pc_keys[i].sdl == sdl)
			return pc_keys[i].key;
	return 0;
}

int lcd_key_from_name(const char *name)
{
	if (name[0] >= '0' && name[0] <= '9' && name[1] == 0)
		return name[0];
	if (name[0] && name[1] == 0 && lcd_letter_key(name[0]))
		return lcd_letter_key(name[0]);
	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
		if (strcmp(names[i].name, name) == 0)
			return names[i].key;
	return 0;
}

jint lcd_game_action(jint key)
{
	switch (key) {
	case LCD_KEY_UP: case '2': return UP;
	case LCD_KEY_DOWN: case '8': return DOWN;
	case LCD_KEY_LEFT: case '4': return LEFT;
	case LCD_KEY_RIGHT: case '6': return RIGHT;
	case LCD_KEY_SELECT: case '5': return FIRE;
	case '7': return GAME_A;
	case '9': return GAME_B;
	case LCD_KEY_STAR: return GAME_C;
	case LCD_KEY_POUND: return GAME_D;
	default: return 0;
	}
}

jint lcd_key_code(jint action)
{
	switch (action) {
	case UP: return LCD_KEY_UP;
	case DOWN: return LCD_KEY_DOWN;
	case LEFT: return LCD_KEY_LEFT;
	case RIGHT: return LCD_KEY_RIGHT;
	case FIRE: return LCD_KEY_SELECT;
	case GAME_A: return '7';
	case GAME_B: return '9';
	case GAME_C: return LCD_KEY_STAR;
	case GAME_D: return LCD_KEY_POUND;
	default:
		rt_throw_new(&java_lang_IllegalArgumentException__class, "game action");
		return 0;
	}
}

/* MIDP 2.0 leaves the names to the device: these are our own, the label of the key on a phone keypad. */
const char *lcd_key_name(jint key)
{
	static const char *const digits[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
	static const char *const nokia[] = {"Up", "Down", "Left", "Right", "Select", "Soft1", "Soft2", "Clear"};
	if (key >= '0' && key <= '9')
		return digits[key - '0'];
	if (key == LCD_KEY_STAR)
		return "*";
	if (key == LCD_KEY_POUND)
		return "#";
	return key >= LCD_KEY_CLEAR && key <= LCD_KEY_UP ? nokia[-key - 1] : NULL;
}
