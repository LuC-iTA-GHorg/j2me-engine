/*
 * lcd_script.c - test scripts (--script <file>): timed key events and screenshots, so a game can be driven and
 * compared without a visible window (--hidden 1). One step per line, '#' starts a comment:
 *   <ms> key <name>     press, and release 80 ms later      <ms> down <name> / <ms> up <name>
 *   <ms> click <x> <y> [right]   mouse click at a logical position, released 80 ms later: a real SDL event that goes
 *                       through lcd_mouse.c, or lcd_pointer.c on a touch Canvas (ignored with --mouse 0)
 *   <ms> wheel up|down  one wheel notch
 *   <ms> shot <file>    PNG of the screen surface           <ms> quit
 * <ms> counts from the start of the MIDlet; key names are those of lcd_keys.c (up, fire, soft1, yes, no, 5...).
 * Reliability: certain (own design).
 */
#include "lcdui.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_STEPS = 1024, KEY_HOLD_MS = 80 };
enum { DOWN = 1, UP, SHOT, QUIT, MDOWN, MUP, WHEEL };

typedef struct { long ms; int op, key, x, y; char *arg; } Step;

static Step steps[MAX_STEPS];
static int nsteps, next;

static int add_at(long ms, int op, int key, int x, int y, const char *arg)
{
	if (nsteps == MAX_STEPS)
		return -1;
	int i = nsteps++;
	while (i > 0 && steps[i - 1].ms > ms) { /* stable insertion by time */
		steps[i] = steps[i - 1];
		i--;
	}
	steps[i].ms = ms;
	steps[i].op = op;
	steps[i].key = key;
	steps[i].x = x;
	steps[i].y = y;
	steps[i].arg = NULL;
	if (arg && (steps[i].arg = malloc(strlen(arg) + 1)) != NULL)
		memcpy(steps[i].arg, arg, strlen(arg) + 1);
	return 0;
}

static int add(long ms, int op, int key, const char *arg)
{
	return add_at(ms, op, key, 0, 0, arg);
}

/* "click x y [right]" (key = SDL button, 1 left or 3 right) and "wheel up|down" (key = 1 up, -1 down). */
static int parse_mouse(const char *line)
{
	long ms;
	int x, y, button = SDL_BUTTON_LEFT;
	char op[16], a[16] = "", b[16] = "";
	if (sscanf(line, "%ld %15s %15s", &ms, op, a) == 3 && strcmp(op, "wheel") == 0 && (strcmp(a, "up") == 0 || strcmp(a, "down") == 0))
		return add(ms, WHEEL, a[0] == 'u' ? 1 : -1, NULL);
	if (sscanf(line, "%ld %15s %d %d %15s", &ms, op, &x, &y, b) < 4 || strcmp(op, "click") != 0)
		return -1;
	if (b[0] && strcmp(b, "right") != 0)
		return -1;
	if (b[0])
		button = SDL_BUTTON_RIGHT;
	return add_at(ms, MDOWN, button, x, y, NULL) || add_at(ms + KEY_HOLD_MS, MUP, button, x, y, NULL);
}

/* Pushes the SDL event of a mouse step, as the operating system would deliver it. */
static void mouse_step(const Step *s)
{
	SDL_Event e;
	memset(&e, 0, sizeof e);
	if (s->op == WHEEL) {
		e.type = SDL_MOUSEWHEEL;
		e.wheel.y = s->key;
		e.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
	} else {
		e.type = s->op == MDOWN ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
		e.button.button = (Uint8)s->key;
		e.button.state = s->op == MDOWN ? SDL_PRESSED : SDL_RELEASED;
		if (!lcd_window_from_logical(s->x, s->y, &e.button.x, &e.button.y))
			return;
	}
	SDL_PushEvent(&e);
}

static int parse_line(char *line, int n)
{
	long ms;
	char op[16], arg[512];
	char *hash = strchr(line, '#');
	if (hash)
		*hash = 0;
	int got = sscanf(line, "%ld %15s %511s", &ms, op, arg);
	if (got <= 0)
		return 0;
	int key = got == 3 ? lcd_key_from_name(arg) : 0;
	if (got == 3 && strcmp(op, "key") == 0 && key)
		return add(ms, DOWN, key, NULL) || add(ms + KEY_HOLD_MS, UP, key, NULL);
	if (got == 3 && (strcmp(op, "down") == 0 || strcmp(op, "up") == 0) && key)
		return add(ms, op[0] == 'd' ? DOWN : UP, key, NULL);
	if (strcmp(op, "click") == 0 || strcmp(op, "wheel") == 0)
		return parse_mouse(line) == 0 ? 0 : (fprintf(stderr, "lcdui: script line %d is not valid\n", n), -1);
	if (got == 3 && strcmp(op, "shot") == 0)
		return add(ms, SHOT, 0, arg);
	if (got == 2 && strcmp(op, "quit") == 0)
		return add(ms, QUIT, 0, NULL);
	fprintf(stderr, "lcdui: script line %d is not valid\n", n);
	return -1;
}

int lcd_script_load(const char *path)
{
	char line[600];
	int n = 0;
	FILE *f = fopen(path, "r");
	if (!f) {
		fprintf(stderr, "lcdui: cannot open the script %s\n", path);
		return -1;
	}
	while (fgets(line, sizeof line, f))
		if (parse_line(line, ++n) != 0) {
			fclose(f);
			return -1;
		}
	fclose(f);
	return 0;
}

void lcd_script_step(jlong elapsed)
{
	while (next < nsteps && steps[next].ms <= elapsed) {
		Step *s = &steps[next++];
		if (s->op >= MDOWN)
			mouse_step(s);
		else if (s->op == DOWN || s->op == UP)
			lcd_key_event(s->op == DOWN ? LCD_EV_PRESS : LCD_EV_RELEASE, s->key);
		else if (s->op == SHOT) {
			lcd_service_repaints();
			lcd_save_screenshot(s->arg);
		} else {
			fflush(stdout);
			midp_platform_quit();
			exit(0);
		}
	}
}
