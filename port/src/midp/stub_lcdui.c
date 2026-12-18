/*
 * stub_lcdui.c - STUB of javax.microedition.lcdui (Displayable, Canvas, Command, Display, Font, Graphics,
 * Image): drawing does nothing; factories return objects; Image.createImage reads only the PNG size from
 * the IHDR chunk; fonts report a fixed cell size. To be replaced by the real lcdui module (docs/ENGINE.md).
 * Source: MIDP 2.0 API (signatures). Reliability: stub.
 */
#include "midp.h"

struct javax_microedition_lcdui_Command {
	struct java_lang_Object super;
	jref label;
	jint type, priority;
};

struct javax_microedition_lcdui_Display {
	struct java_lang_Object super;
	jref current;
};

struct javax_microedition_lcdui_Font {
	struct java_lang_Object super;
	jint face, style, size;
};

extern RtClass javax_microedition_lcdui_Command__class, javax_microedition_lcdui_Display__class;
extern RtClass javax_microedition_lcdui_Font__class, javax_microedition_lcdui_Graphics__class, javax_microedition_lcdui_Image__class;

#define CMD(o) ((struct javax_microedition_lcdui_Command *)(o))
#define GR(o) ((struct javax_microedition_lcdui_Graphics *)(o))
#define IMG(o) ((struct javax_microedition_lcdui_Image *)(o))
#define M(n, d, f) {n, d, (RtFn)f}

/* ---------------------------------------------------------------- Displayable, Canvas */

void javax_microedition_lcdui_Canvas__init__(jref self) { (void)self; }
void javax_microedition_lcdui_Canvas_repaint__(jref self) { (void)self; }
void javax_microedition_lcdui_Canvas_serviceRepaints__(jref self) { (void)self; }
jint javax_microedition_lcdui_Canvas_getWidth__(jref self) { (void)self; return MIDP_STUB_WIDTH; }
jint javax_microedition_lcdui_Canvas_getHeight__(jref self) { (void)self; return MIDP_STUB_HEIGHT; }
jint javax_microedition_lcdui_Canvas_getGameAction__I(jref self, jint key) { (void)self; (void)key; return 0; }
void javax_microedition_lcdui_Canvas_setFullScreenMode__Z(jref self, jint on) { (void)self; (void)on; }

static const RtMethod displayable_methods[] = {
	M("getWidth", "()I", javax_microedition_lcdui_Canvas_getWidth__),
	M("getHeight", "()I", javax_microedition_lcdui_Canvas_getHeight__),
};
static const uint16_t displayable_refs[] = {offsetof(struct javax_microedition_lcdui_Displayable, title)};

RtClass javax_microedition_lcdui_Displayable__class = {
	.name = "javax/microedition/lcdui/Displayable", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct javax_microedition_lcdui_Displayable), .refs = displayable_refs, .nrefs = 1,
	.methods = displayable_methods, .nmethods = 2, .init_state = RT_INIT_DONE,
};

static const RtMethod canvas_methods[] = {
	M("repaint", "()V", javax_microedition_lcdui_Canvas_repaint__),
	M("serviceRepaints", "()V", javax_microedition_lcdui_Canvas_serviceRepaints__),
	M("getGameAction", "(I)I", javax_microedition_lcdui_Canvas_getGameAction__I),
	M("setFullScreenMode", "(Z)V", javax_microedition_lcdui_Canvas_setFullScreenMode__Z),
};

RtClass javax_microedition_lcdui_Canvas__class = {
	.name = "javax/microedition/lcdui/Canvas", .super = &javax_microedition_lcdui_Displayable__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT, .size = sizeof(struct javax_microedition_lcdui_Canvas),
	.methods = canvas_methods, .nmethods = sizeof(canvas_methods) / sizeof(canvas_methods[0]), .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Command */

void javax_microedition_lcdui_Command__init__Ljava_lang_String_2II(jref self, jref label, jint type, jint priority)
{
	CMD(self)->label = label;
	CMD(self)->type = type;
	CMD(self)->priority = priority;
}

jint javax_microedition_lcdui_Command_getCommandType__(jref self) { return CMD(self)->type; }
jref javax_microedition_lcdui_Command_getLabel__(jref self) { return CMD(self)->label; }
jint javax_microedition_lcdui_Command_getPriority__(jref self) { return CMD(self)->priority; }

static const RtMethod command_methods[] = {
	M("getCommandType", "()I", javax_microedition_lcdui_Command_getCommandType__),
	M("getLabel", "()Ljava/lang/String;", javax_microedition_lcdui_Command_getLabel__),
	M("getPriority", "()I", javax_microedition_lcdui_Command_getPriority__),
};
static const uint16_t command_refs[] = {offsetof(struct javax_microedition_lcdui_Command, label)};

RtClass javax_microedition_lcdui_Command__class = {
	.name = "javax/microedition/lcdui/Command", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Command), .refs = command_refs, .nrefs = 1,
	.methods = command_methods, .nmethods = 3, .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Display */

static jref the_display;

jref javax_microedition_lcdui_Display_getDisplay__Ljavax_microedition_midlet_MIDlet_2(jref midlet)
{
	(void)midlet;
	if (!the_display) {
		rt_root_add(&the_display);
		the_display = rt_new(&javax_microedition_lcdui_Display__class);
	}
	return the_display;
}

void javax_microedition_lcdui_Display_setCurrent__Ljavax_microedition_lcdui_Displayable_2(jref self, jref d)
{
	((struct javax_microedition_lcdui_Display *)self)->current = d;
}

jref javax_microedition_lcdui_Display_getCurrent__(jref self)
{
	return ((struct javax_microedition_lcdui_Display *)self)->current;
}

static const RtMethod display_methods[] = {
	M("setCurrent", "(Ljavax/microedition/lcdui/Displayable;)V", javax_microedition_lcdui_Display_setCurrent__Ljavax_microedition_lcdui_Displayable_2),
	M("getCurrent", "()Ljavax/microedition/lcdui/Displayable;", javax_microedition_lcdui_Display_getCurrent__),
};
static const uint16_t display_refs[] = {offsetof(struct javax_microedition_lcdui_Display, current)};

RtClass javax_microedition_lcdui_Display__class = {
	.name = "javax/microedition/lcdui/Display", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Display), .refs = display_refs, .nrefs = 1,
	.methods = display_methods, .nmethods = 2, .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Font */

enum { STUB_CHAR_W = 6, STUB_CHAR_H = 12 };

jref javax_microedition_lcdui_Font_getFont__III(jint face, jint style, jint size)
{
	jref f = rt_new(&javax_microedition_lcdui_Font__class);
	((struct javax_microedition_lcdui_Font *)f)->face = face;
	((struct javax_microedition_lcdui_Font *)f)->style = style;
	((struct javax_microedition_lcdui_Font *)f)->size = size;
	return f;
}

jref javax_microedition_lcdui_Font_getDefaultFont__(void) { return javax_microedition_lcdui_Font_getFont__III(0, 0, 0); }
jint javax_microedition_lcdui_Font_getHeight__(jref self) { (void)self; return STUB_CHAR_H; }

jint javax_microedition_lcdui_Font_stringWidth__Ljava_lang_String_2(jref self, jref s)
{
	(void)self;
	return rt_nchk(s) ? 0 : RT_STR_LEN(s) * STUB_CHAR_W;
}

jint javax_microedition_lcdui_Font_substringWidth__Ljava_lang_String_2II(jref self, jref s, jint off, jint n)
{
	(void)self;
	(void)off;
	return rt_nchk(s) ? 0 : n * STUB_CHAR_W;
}

jint javax_microedition_lcdui_Font_charWidth__C(jref self, jint c) { (void)self; (void)c; return STUB_CHAR_W; }

static const RtMethod font_methods[] = {
	M("getHeight", "()I", javax_microedition_lcdui_Font_getHeight__),
	M("stringWidth", "(Ljava/lang/String;)I", javax_microedition_lcdui_Font_stringWidth__Ljava_lang_String_2),
	M("substringWidth", "(Ljava/lang/String;II)I", javax_microedition_lcdui_Font_substringWidth__Ljava_lang_String_2II),
	M("charWidth", "(C)I", javax_microedition_lcdui_Font_charWidth__C),
};

RtClass javax_microedition_lcdui_Font__class = {
	.name = "javax/microedition/lcdui/Font", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct javax_microedition_lcdui_Font), .methods = font_methods, .nmethods = 4, .init_state = RT_INIT_DONE,
};
