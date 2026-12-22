/*
 * lcdui.h - internals of the lcdui module (javax.microedition.lcdui and com.nokia.mid.ui.FullCanvas on SDL2):
 * configuration, the screen surface, the window, the key codes of the phone, raster operations, images, fonts
 * and the loop that ties Thread.sleep, repaint/serviceRepaints and the SDL events together (docs/LCDUI.md).
 * Reliability: certain (own design, MIDP 2.0 and Nokia UI API specifications).
 */
#ifndef J2ME_LCDUI_H
#define J2ME_LCDUI_H

#include "midp.h"
#include "jio.h"
#include "rt_main.h"

/* ---------------------------------------------------------------- configuration (lcd_config.c) */

typedef struct LcdConfig {
	int width, height;    /* logical screen size that Canvas.getWidth/getHeight report */
	int scale;            /* pixels per logical pixel of every surface: 1, or 2 or 4 for the HD target */
	int window_scale;     /* initial window size, in multiples of the logical size */
	int fullscreen;       /* start in full screen (F11 toggles) */
	int hidden;           /* no visible window (tests): drawing and screenshots still work */
	int fps;              /* maximum frames presented per second */
	int scale2x;          /* images without an HD file: 1 Scale2x, 0 pixel copies */
	int mouse;            /* 1: the mouse acts as phone keys (lcd_mouse.c) or touch pointer (lcd_pointer.c), 0: ignored */
	int letter_keys;      /* 1: PC letters A-Z give the digit keys of the ITU E.161 keypad (lcd_keys.c), 0: ignored */
	const char *hd_dir;   /* folder of HD replacement images, or NULL */
	const char *script;   /* test script (lcd_script.c), or NULL */
} LcdConfig;

extern LcdConfig lcd_cfg;
int lcd_config_load(void); /* reads the --options through rt_option; 0 or -1 with a message */

/* ---------------------------------------------------------------- surfaces and raster (lcd_raster.c) */

int lcd_surface_alloc(LcdSurface *s, int w, int h, int scale, uint32_t fill);
void lcd_surface_free(LcdSurface *s);
/* Clip rectangle in logical pixels of the surface: x0 <= x < x1, y0 <= y < y1. */
typedef struct LcdClip { int x0, y0, x1, y1; } LcdClip;
void lcd_fill(LcdSurface *s, const LcdClip *c, int x, int y, int w, int h, uint32_t argb);
void lcd_line(LcdSurface *s, const LcdClip *c, int x0, int y0, int x1, int y1, uint32_t argb, int dotted);
void lcd_triangle(LcdSurface *s, const LcdClip *c, const int *xs, const int *ys, uint32_t argb); /* 3 corners */
/* Copies the source rectangle (logical pixels) of an image to x, y, blending by the source alpha. */
void lcd_blit(LcdSurface *dst, const LcdClip *c, const LcdSurface *src, int sx, int sy, int w, int h, int x, int y);
/* The same with a MIDP 2.0 Sprite transform t (0-7) of the source region; (x, y) is the top left of the result. */
void lcd_blit_transform(LcdSurface *dst, const LcdClip *c, const LcdSurface *src, int sx, int sy, int w, int h, int t,
	int x, int y);
/* Fills the logical pixel (x, y) at sub-pixel mask: draws only the scale x scale cells set in mask (row major,
 * bit 0 = top left); used by the font to draw smoother glyphs on the HD target. */
void lcd_cell(LcdSurface *s, const LcdClip *c, int x, int y, uint32_t argb, uint32_t mask);

/* ---------------------------------------------------------------- Graphics (lcd_graphics.c) */

#define LCD_GR(o) ((struct javax_microedition_lcdui_Graphics *)(o))
jref lcd_graphics_new(LcdSurface *target, jref owner);
void lcd_graphics_reset(jref g, int w, int h); /* state of a new paint: origin, full clip, black, default font */
void lcd_graphics_clip(jref g, LcdClip *c);    /* current clip, intersected with the surface */
/* Anchor points of Graphics (MIDP 2.0 values). */
enum { LCD_HCENTER = 1, LCD_VCENTER = 2, LCD_LEFT = 4, LCD_RIGHT = 8, LCD_TOP = 16, LCD_BOTTOM = 32, LCD_BASELINE = 64,
	LCD_HMASK = LCD_LEFT | LCD_RIGHT | LCD_HCENTER };
/* Horizontal and vertical parts of an anchor (0 is TOP | LEFT); the vertical one is TOP, BOTTOM or `middle` (VCENTER
 * for images, BASELINE for text). Returns -1 if the anchor is not valid. */
int lcd_anchor_parts(jint anchor, int middle, int *hz, int *vt);
/* Moves (x, y) from the anchor point to the top left of a w x h box; -1 for an invalid anchor (0 is TOP | LEFT). */
int lcd_anchor_box(jint anchor, int w, int h, jint *x, jint *y);

/* ---------------------------------------------------------------- images and HD (lcd_image.c, lcd_hd.c) */

#define LCD_IMG(o) ((struct javax_microedition_lcdui_Image *)(o))
/* Pixels at lcd_cfg.scale for a PNG of the application: an HD file (2x, enlarged again at 4x) if one exists
 * (exactly twice the size), otherwise Scale2x or pixel copies. Returns 0 or -1 (not a PNG). */
int lcd_hd_image(const uint8_t *png, size_t len, LcdSurface *out);
jref lcd_image_mutable(jint w, jint h, uint32_t argb); /* filled with argb; IllegalArgumentException for a bad size */
jref javax_microedition_lcdui_Image_createImage__II(jint w, jint h); /* also the buffer of a GameCanvas */

/* ---------------------------------------------------------------- fonts (lcd_font.c, lcd_glyphs.c) */

typedef struct LcdGlyph {
	uint8_t width;        /* advance in logical pixels, spacing included */
	uint16_t rows[12];    /* bit x (0 = left) of row y: rows 0-1 accents, 2-9 capital height, 10-11 descenders */
} LcdGlyph;

enum { LCD_GLYPH_ROWS = 12, LCD_GLYPH_BASE = 10 }; /* the baseline is under row 9 */
const LcdGlyph *lcd_glyph(jint ch);                /* never NULL: unknown characters give '?' */
void lcd_font_draw(jref g, jref font, const jchar *s, int n, int x, int y, int anchor);
int lcd_font_chars_width(jref font, const jchar *s, int n);

/* ---------------------------------------------------------------- keys (lcd_keys.c) */

enum {
	LCD_KEY_SOFT1 = -6, LCD_KEY_SOFT2 = -7, LCD_KEY_UP = -1, LCD_KEY_DOWN = -2, LCD_KEY_LEFT = -3,
	LCD_KEY_RIGHT = -4, LCD_KEY_SELECT = -5, LCD_KEY_CLEAR = -8, LCD_KEY_STAR = 42, LCD_KEY_POUND = 35,
	LCD_KEY_YES = 0x10000 /* PC only (Enter): lcd_soft_yes_key decides it when pressed, the game never sees it */
};
int lcd_key_from_sdl(int sdl_keycode);   /* phone key code, or 0 if the PC key is not mapped */
int lcd_key_from_name(const char *name); /* names of the test script ("fire", "soft1", "5"...), 0 if unknown */
jint lcd_game_action(jint key);          /* Canvas.getGameAction */
jint lcd_key_code(jint action);          /* Canvas.getKeyCode */
const char *lcd_key_name(jint key);      /* Canvas.getKeyName; NULL for a code no key sends */
/* Yes and no keys (lcd_soft.c): soft key labels read while drawing, and the key that answers yes or no now. */
void lcd_soft_label_read(jint command_type, jint label_length); /* Command.getLabel */
void lcd_soft_frame_presented(void);          /* a painted frame went to the window */
int lcd_soft_yes_key(void);                   /* left soft key if a positive command label is shown, else select */
int lcd_soft_no_key(void);                    /* right soft key */
int lcd_soft_positive(jint command_type);       /* the command goes on the left soft key, else on the right one */
int lcd_soft_key(int event_type, int key);    /* the phone key of a key event: LCD_KEY_YES decided, others unchanged */

/* ---------------------------------------------------------------- screen and loop (lcd_window.c, lcd_loop.c) */

extern LcdSurface lcd_screen;                    /* what the current Canvas paints into */
int lcd_window_open(void);
void lcd_window_close(void);
struct SDL_Window;
void lcd_window_icon(struct SDL_Window *w);        /* icon of the JAR, unless the executable has one (lcd_icon.c) */
void lcd_window_present(void);                   /* copies lcd_screen to the window */
void lcd_window_toggle_fullscreen(void);
/* Events: returns 1 and fills *ev while events are pending (keys already translated), 0 when none is left. */
typedef struct LcdEvent { int type, key, x, y; } LcdEvent; /* x, y: logical position of a pointer event */
enum { LCD_EV_PRESS = 1, LCD_EV_RELEASE, LCD_EV_REPEAT, LCD_EV_QUIT, LCD_EV_HIDE, LCD_EV_SHOW,
	LCD_EV_POINTER_PRESS, LCD_EV_POINTER_RELEASE, LCD_EV_POINTER_DRAG };
int lcd_window_poll(LcdEvent *ev);
/* Logical screen pixel to window pixels (centre of the pixel), for the clicks of the test script. */
int lcd_window_from_logical(int x, int y, int *wx, int *wy);
/* Window position to a logical screen pixel (zoom, centring, black bars): 1 inside the screen, 0 outside or without a
 * window; outside, *x and *y are the nearest pixel of the screen. */
int lcd_window_to_logical(int wx, int wy, int *x, int *y);

/* Mouse (lcd_mouse.c): the SDL events turned into key events. */
int lcd_mouse_event(const void *sdl_event, LcdEvent *ev); /* 1 if it produced a key event */
int lcd_mouse_pending(LcdEvent *ev);                      /* the release that follows a wheel press */
/* Pointer (lcd_pointer.c): the left button as the pointer of a touch screen, for a Canvas that takes pointer events. */
int lcd_canvas_wants_pointer(jref canvas);               /* its class overrides pointerPressed, Released or Dragged */
int lcd_pointer_owns(const void *sdl_event);             /* the event belongs to the pointer, not to lcd_mouse.c */
int lcd_pointer_event(const void *sdl_event, LcdEvent *ev); /* 1 if it produced a pointer event */

void lcd_set_current(jref displayable);          /* Display.setCurrent: hide/show notifications, repaint */
jref lcd_current(void);
void lcd_service_repaints(void);                 /* paints the current Canvas now if a repaint is pending */
void lcd_key_event(int type, int key);           /* calls keyPressed/keyReleased/keyRepeated of the current Canvas */
/* High-level screens (lcd_high.c, lcd_list.c): Screen, that is List and Form. */
int lcd_high_is(jref displayable);
void lcd_high_show(void);                        /* setCurrent: draw it, from its first line */
int lcd_high_paint(jref displayable, jref g);    /* 1 if it had to be drawn */
void lcd_high_key(jref displayable, int type, int key);
void lcd_list_init(void);                        /* List.SELECT_COMMAND */
/* Commands of a Displayable (lcd_form.c). */
void javax_microedition_lcdui_Displayable_addCommand__Ljavax_microedition_lcdui_Command_2(jref self, jref cmd);
void javax_microedition_lcdui_Displayable_removeCommand__Ljavax_microedition_lcdui_Command_2(jref self, jref cmd);
void javax_microedition_lcdui_Displayable_setCommandListener__Ljavax_microedition_lcdui_CommandListener_2(jref self, jref l);
/* Graphics.drawRegion and Image.getRGB (lcd_region.c). */
void javax_microedition_lcdui_Graphics_drawRegion__Ljavax_microedition_lcdui_Image_2IIIIIIII(jref g, jref img, jint sx, jint sy,
	jint w, jint h, jint t, jint x, jint y, jint anchor);
void javax_microedition_lcdui_Image_getRGB___3IIIIIII(jref self, jref data, jint off, jint scan, jint x, jint y, jint w, jint h);
void lcd_call_serially(jref r);                  /* Display.callSerially: queued, run by the loop after repaints */
void lcd_flushed(jref canvas);                 /* GameCanvas.flushGraphics wrote lcd_screen: present it if canvas is current */
int lcd_save_screenshot(const char *path);       /* PNG of lcd_screen at its full resolution */

/* Test script (lcd_script.c): timed key presses and screenshots. */
int lcd_script_load(const char *path);
void lcd_script_step(jlong elapsed_ms);

#endif
