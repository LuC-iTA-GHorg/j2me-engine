/*
 * midp.h - layouts of the MIDP / Nokia classes that game classes may extend or that several modules share
 * (their structs start the struct of the game class), and the MIDlet launcher. lcdui is implemented in
 * src/lcdui/, m3g in src/m3gbind/, media and rms in src/media/ and src/rms/.
 * Reliability: certain (own design).
 */
#ifndef J2ME_MIDP_H
#define J2ME_MIDP_H

#include "jl.h"

struct javax_microedition_midlet_MIDlet {
	struct java_lang_Object super;
	jint destroyed;
};

struct javax_microedition_lcdui_Displayable {
	struct java_lang_Object super;
	jref title; /* String or NULL */
	jint shown; /* 1 while it is the current displayable */
	jref commands; /* Vector of Command (addCommand), or NULL */
	jref listener; /* CommandListener, or NULL */
};

struct javax_microedition_lcdui_Canvas {
	struct javax_microedition_lcdui_Displayable super;
	jint full_screen;    /* setFullScreenMode(true), or a Nokia FullCanvas */
	jint repaint_needed; /* repaint() called and paint() not run yet */
};

struct com_nokia_mid_ui_FullCanvas {
	struct javax_microedition_lcdui_Canvas super;
};

/* MIDP 2.0 javax.microedition.lcdui.game.GameCanvas: a Canvas with an off-screen buffer of the screen size. */
struct javax_microedition_lcdui_game_GameCanvas {
	struct javax_microedition_lcdui_Canvas super;
	jref buffer;        /* mutable Image of the off-screen buffer */
	jint suppress_keys; /* GameCanvas(true): game keys are not delivered to keyPressed/keyReleased/keyRepeated */
};

/* A pixel buffer of logical size w x h drawn at `scale` pixels per logical pixel (HD target: scale 2 or 4).
 * Pixels are 0xAARRGGBB, row after row, (w * scale) x (h * scale). */
typedef struct LcdSurface {
	int w, h, scale;
	uint32_t *px;
} LcdSurface;

/* Graphics: state of MIDP 2.0 (colour, translation, clip, stroke, font) and the surface it draws into.
 * The clip is kept in surface coordinates (translation already applied), in logical pixels. */
struct javax_microedition_lcdui_Graphics {
	struct java_lang_Object super;
	jint color, tx, ty, cx, cy, cw, ch, stroke;
	jref font;
	jref owner;          /* Image drawn into (mutable image), or NULL for the screen; keeps it alive */
	LcdSurface *target;  /* not owned */
};

struct javax_microedition_lcdui_Image {
	struct java_lang_Object super;
	jint width, height, mutable_;
	LcdSurface surf;     /* pixels at the scale of the screen surface; freed by the class finalizer */
};

RT_THROWABLE_LAYOUT(javax_microedition_media_MediaException)
RT_THROWABLE_LAYOUT(javax_microedition_rms_RecordStoreException)
RT_THROWABLE_LAYOUT(javax_microedition_rms_RecordStoreNotFoundException)
RT_THROWABLE_LAYOUT(javax_microedition_rms_InvalidRecordIDException)

extern RtClass javax_microedition_midlet_MIDlet__class, javax_microedition_lcdui_Displayable__class;
extern RtClass javax_microedition_lcdui_Canvas__class, com_nokia_mid_ui_FullCanvas__class;
extern RtClass javax_microedition_lcdui_Graphics__class, javax_microedition_lcdui_Image__class;
extern RtClass javax_microedition_lcdui_game_GameCanvas__class;

/* The screen and the platform loop (src/lcdui/). midp_platform_init opens the window and installs the sleep
 * hook; midp_platform_quit closes it. midp_platform_midlet tells the loop which MIDlet to destroy when the
 * user closes the window. */
int midp_platform_init(void);
void midp_platform_midlet(jref midlet);
void midp_platform_quit(void);
/* After startApp and the threads: ms to sleep between two cycles while the MIDlet lives on events, -1 when nothing can
 * happen any more. A Canvas alone does not count: its game loop is a thread that has ended. */
int midp_platform_waiting_ms(void);

#endif
