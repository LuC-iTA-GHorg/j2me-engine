/*
 * lcd_loop.c - the platform loop of a MIDlet on the cooperative runtime (docs/LCDUI.md).
 *
 * There is no event thread: the game thread runs everything. At every Thread.sleep/yield the sleep hook
 * (1) delivers the pending SDL events to the current Canvas (key and pointer events, hide/show),
 * (2) runs the test script, (3) paints the current Canvas if a repaint is pending, as an event thread would,
 * (4) runs the Runnables queued by Display.callSerially, as the event thread does after the repaint cycle,
 * (5) presents a painted frame at most --fps times per second, sleeping until its time slot, then
 * (6) sleeps through the previous hook (the plain sleep, or the --run-ms deadline). serviceRepaints paints at
 * once, in the caller, as MIDP requires. paint() always gets the same Graphics on the persistent screen surface,
 * reset to the state MIDP defines for a new paint (origin, full clip, black, default font, solid stroke), so
 * what the game does not redraw stays on screen. While a serial Runnable runs, the event thread is busy: a sleep
 * inside it only presents frames (no events, repaints or other serial calls). The launcher keeps cycling while
 * serial calls are pending, a Timer is used or a high-level screen is shown (midlet.c).
 * Closing the window calls destroyApp(true) once; a second close, notifyDestroyed or 3 s without the game
 * thread ending exits. Reliability: certain (own design; MIDP 2.0 Canvas and MIDlet life cycle).
 */
#include "lcdui.h"
#include "m3g_png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

LcdSurface lcd_screen;

static jref current, screen_g, midlet, serial; /* serial: Object[] of Runnables queued by callSerially */
static jint nserial;
static int in_serial;    /* a callSerially Runnable is running: the event thread is busy */
static RtSleepHook next_hook;
static jlong start_ms, last_present, quit_ms;
static int painted, quitting;

/* Calls a ()V method, an (I)V or (Z)V one with arg, an (II)V one with arg and arg2, or paint with the screen
 * Graphics; exceptions are reported and dropped, as an event thread would. */
static void call2(jref obj, const char *name, const char *desc, jint arg, jint arg2)
{
	RtFn fn = rt_find_method(obj->cls, name, desc);
	if (!fn)
		return;
	if (desc[1] == 'I' && desc[2] == 'I')
		((void (*)(jref, jint, jint))fn)(obj, arg, arg2);
	else if (desc[1] == 'I' || desc[1] == 'Z')
		((void (*)(jref, jint))fn)(obj, arg);
	else if (desc[1] == 'L')
		((void (*)(jref, jref))fn)(obj, screen_g);
	else
		((void (*)(jref))fn)(obj);
	if (rt_exc)
		rt_report_uncaught(name);
}

static void call(jref obj, const char *name, const char *desc, jint arg) { call2(obj, name, desc, arg, 0); }

static int is_canvas(jref d) { return d && rt_is_assignable(d->cls, &javax_microedition_lcdui_Canvas__class); }

static void paint_now(void)
{
	struct javax_microedition_lcdui_Canvas *c = (struct javax_microedition_lcdui_Canvas *)current;
	c->repaint_needed = 0;
	lcd_graphics_reset(screen_g, lcd_cfg.width, lcd_cfg.height);
	call(current, "paint", "(Ljavax/microedition/lcdui/Graphics;)V", 0);
	painted = 1;
}

void lcd_service_repaints(void)
{
	if (is_canvas(current) && ((struct javax_microedition_lcdui_Canvas *)current)->repaint_needed)
		paint_now();
	else if (lcd_high_paint(current, screen_g))
		painted = 1;
}

void lcd_set_current(jref d)
{
	RT_NATIVE_FRAME(F, r, 1, "Display.setCurrent");
	r[0] = current;
	if (d != current) {
		current = d;
		if (r[0]) {
			((struct javax_microedition_lcdui_Displayable *)r[0])->shown = 0;
			call(r[0], "hideNotify", "()V", 0);
		}
		if (d) {
			((struct javax_microedition_lcdui_Displayable *)d)->shown = 1;
			call(d, "showNotify", "()V", 0);
		}
	}
	if (is_canvas(current))
		((struct javax_microedition_lcdui_Canvas *)current)->repaint_needed = 1;
	else
		lcd_high_show();
	rt_leave(&F);
}

jref lcd_current(void) { return current; }

void lcd_key_event(int type, int key)
{
	static const char *const names[] = {NULL, "keyPressed", "keyReleased", "keyRepeated"};
	if (type < LCD_EV_PRESS || type > LCD_EV_REPEAT)
		return;
	if (!is_canvas(current)) {
		if (lcd_high_is(current))
			lcd_high_key(current, type, key);
		return;
	}
	if (rt_is_assignable(current->cls, &javax_microedition_lcdui_game_GameCanvas__class) &&
	    ((struct javax_microedition_lcdui_game_GameCanvas *)current)->suppress_keys && lcd_game_action(key) != 0)
		return; /* MIDP 2.0 GameCanvas(true): game keys reach only getKeyStates */
	call(current, names[type], "(I)V", lcd_soft_key(type, key));
}

static void pointer_event(const LcdEvent *ev)
{
	static const char *const names[] = {"pointerPressed", "pointerReleased", "pointerDragged"};
	if (is_canvas(current))
		call2(current, names[ev->type - LCD_EV_POINTER_PRESS], "(II)V", ev->x, ev->y);
}

void lcd_flushed(jref canvas)
{
	if (canvas == current)
		painted = 1;
}

int lcd_save_screenshot(const char *path)
{
	int w = lcd_screen.w * lcd_screen.scale, h = lcd_screen.h * lcd_screen.scale;
	uint8_t *rgba = malloc((size_t)w * (size_t)h * 4);
	if (!rgba)
		return -1;
	for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
		uint32_t v = lcd_screen.px[i];
		rgba[i * 4] = (uint8_t)(v >> 16);
		rgba[i * 4 + 1] = (uint8_t)(v >> 8);
		rgba[i * 4 + 2] = (uint8_t)v;
		rgba[i * 4 + 3] = 255;
	}
	int rc = m3g_png_write(path, rgba, w, h);
	free(rgba);
	if (rc != 0)
		fprintf(stderr, "lcdui: cannot write %s\n", path);
	return rc;
}

static void finish(void)
{
	fflush(stdout);
	midp_platform_quit();
	exit(0);
}

static void quit_request(void)
{
	if (quitting || !midlet)
		finish();
	quitting = 1;
	quit_ms = rt_time_millis();
	call(midlet, "destroyApp", "(Z)V", 1);
	((struct javax_microedition_midlet_MIDlet *)midlet)->destroyed = 1;
}

static void pump_events(void)
{
	LcdEvent ev;
	while (lcd_window_poll(&ev)) {
		if (ev.type == LCD_EV_QUIT)
			quit_request();
		else if (ev.type == LCD_EV_HIDE && current)
			call(current, "hideNotify", "()V", 0);
		else if (ev.type == LCD_EV_SHOW && current)
			call(current, "showNotify", "()V", 0);
		else if (ev.type >= LCD_EV_POINTER_PRESS)
			pointer_event(&ev);
		else
			lcd_key_event(ev.type, ev.key);
	}
}

void lcd_call_serially(jref r)
{
	RT_NATIVE_FRAME(F, f, 1, "Display.callSerially");
	f[0] = r;
	if (!serial || nserial == RT_ALEN(serial)) {
		jref bigger = rt_new_array(rt_array_of(&java_lang_Object__class), serial ? nserial * 2 : 8);
		if (serial)
			memcpy(RT_ADATA(bigger, jref), RT_ADATA(serial, jref), (size_t)nserial * sizeof(jref));
		serial = bigger;
	}
	RT_ADATA(serial, jref)[nserial++] = f[0];
	rt_leave(&F);
}

int midp_platform_waiting_ms(void)
{
	if (nserial > 0)
		return 0;
	return jl_timer_used() || lcd_high_is(current) ? 1 : -1;
}

/* Runs the Runnables queued so far, in order; those they queue run at the next cycle. */
static void run_serial(void)
{
	RT_NATIVE_FRAME(F, f, 1, "callSerially run");
	jint n = nserial;
	in_serial = 1;
	for (jint i = 0; i < n; i++) {
		f[0] = RT_ADATA(serial, jref)[0];
		memmove(RT_ADATA(serial, jref), RT_ADATA(serial, jref) + 1, (size_t)(nserial - 1) * sizeof(jref));
		RT_ADATA(serial, jref)[--nserial] = NULL;
		call(f[0], "run", "()V", 0);
	}
	in_serial = 0;
	rt_leave(&F);
}

static void sleep_hook(jlong ms)
{
	jlong now = rt_time_millis();
	if (midlet && ((struct javax_microedition_midlet_MIDlet *)midlet)->destroyed && (!quitting || now - quit_ms > 3000))
		finish();
	if (!in_serial) {
		pump_events();
		lcd_script_step(now - start_ms);
		lcd_service_repaints();
		if (nserial > 0)
			run_serial();
	}
	if (painted) {
		jlong slot = last_present + 1000 / lcd_cfg.fps, wait = slot - rt_time_millis();
		if (wait > ms)
			ms = wait;
		next_hook(ms);
		lcd_window_present();
		lcd_soft_frame_presented();
		last_present = rt_time_millis();
		painted = 0;
		return;
	}
	next_hook(ms);
}

int midp_platform_init(void)
{
	if (lcd_config_load() != 0 || rt_options_unused() != 0)
		return -1;
	if (lcd_surface_alloc(&lcd_screen, lcd_cfg.width, lcd_cfg.height, lcd_cfg.scale, 0xFF000000u) != 0 || lcd_window_open() != 0)
		return -1;
	if (lcd_cfg.script && lcd_script_load(lcd_cfg.script) != 0)
		return -1;
	rt_root_add(&current);
	rt_root_add(&screen_g);
	rt_root_add(&midlet);
	rt_root_add(&serial);
	screen_g = lcd_graphics_new(&lcd_screen, NULL);
	lcd_list_init();
	next_hook = rt_set_sleep_hook(sleep_hook);
	start_ms = rt_time_millis();
	return 0;
}

void midp_platform_midlet(jref m) { midlet = m; }

void midp_platform_quit(void)
{
	lcd_window_close();
}
