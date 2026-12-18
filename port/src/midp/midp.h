/*
 * midp.h - layouts of the MIDP / Nokia classes that game classes may extend (their structs start the struct
 * of the game class), and the MIDlet launcher. The lcdui, m3g, media and rms modules are stubs for now
 * (stub_*.c): every call does nothing, factories return objects so that a translated MIDlet starts.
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
};

struct javax_microedition_lcdui_Canvas {
	struct javax_microedition_lcdui_Displayable super;
};

struct com_nokia_mid_ui_FullCanvas {
	struct javax_microedition_lcdui_Canvas super;
};

/* Graphics: current colour, clip rectangle, stroke and font (the stubs keep the state, draw nothing). */
struct javax_microedition_lcdui_Graphics {
	struct java_lang_Object super;
	jint color, cx, cy, cw, ch, stroke;
	jref font;
};

struct javax_microedition_lcdui_Image {
	struct java_lang_Object super;
	jint width, height;
};

RT_THROWABLE_LAYOUT(javax_microedition_media_MediaException)
RT_THROWABLE_LAYOUT(javax_microedition_rms_RecordStoreException)
RT_THROWABLE_LAYOUT(javax_microedition_rms_RecordStoreNotFoundException)
RT_THROWABLE_LAYOUT(javax_microedition_rms_InvalidRecordIDException)

extern RtClass javax_microedition_midlet_MIDlet__class, javax_microedition_lcdui_Displayable__class;
extern RtClass javax_microedition_lcdui_Canvas__class, com_nokia_mid_ui_FullCanvas__class;

/* Size of the phone screen reported by the stubs (to be decided with the real lcdui module). */
enum { MIDP_STUB_WIDTH = 176, MIDP_STUB_HEIGHT = 208 };

#endif
