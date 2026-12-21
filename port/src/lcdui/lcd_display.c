/*
 * lcd_display.c - javax.microedition.lcdui Display, Displayable, Canvas and Command, and the Nokia
 * com.nokia.mid.ui.FullCanvas. A Canvas reports the whole logical screen (lcd_cfg) in both normal and full
 * screen mode: the runtime draws no title or soft key bar, games that use commands on a plain Canvas would need
 * one (none so far). Commands keep their label, type and priority for the game to read. hasPointerEvents and
 * hasPointerMotionEvents are true for a Canvas whose class overrides a pointer method (lcd_pointer.c).
 * Source: MIDP 2.0 (Display, Displayable, Canvas: repaint, serviceRepaints, getGameAction, getKeyCode, getKeyName, default
 * event methods that do nothing); Nokia UI API (FullCanvas: full screen, soft keys delivered as key codes).
 * Reliability: certain.
 */
#include "lcdui.h"

#define M(n, d, f) {n, d, (RtFn)f}
#define CV(o) ((struct javax_microedition_lcdui_Canvas *)(o))
#define DSP(o) ((struct javax_microedition_lcdui_Displayable *)(o))

struct javax_microedition_lcdui_Command {
	struct java_lang_Object super;
	jref label;
	jint type, priority;
};

struct javax_microedition_lcdui_Display {
	struct java_lang_Object super;
};

extern RtClass javax_microedition_lcdui_Command__class, javax_microedition_lcdui_Display__class;
#define CMD(o) ((struct javax_microedition_lcdui_Command *)(o))

/* ---------------------------------------------------------------- Displayable */

jint javax_microedition_lcdui_Displayable_getWidth__(jref self) { (void)self; return lcd_cfg.width; }
jint javax_microedition_lcdui_Displayable_getHeight__(jref self) { (void)self; return lcd_cfg.height; }
jint javax_microedition_lcdui_Displayable_isShown__(jref self) { return DSP(self)->shown; }
jref javax_microedition_lcdui_Displayable_getTitle__(jref self) { return DSP(self)->title; }
void javax_microedition_lcdui_Displayable_setTitle__Ljava_lang_String_2(jref self, jref t) { DSP(self)->title = t; }

static const RtMethod displayable_methods[] = {
	M("getWidth", "()I", javax_microedition_lcdui_Displayable_getWidth__),
	M("getHeight", "()I", javax_microedition_lcdui_Displayable_getHeight__),
	M("isShown", "()Z", javax_microedition_lcdui_Displayable_isShown__),
	M("getTitle", "()Ljava/lang/String;", javax_microedition_lcdui_Displayable_getTitle__),
	M("setTitle", "(Ljava/lang/String;)V", javax_microedition_lcdui_Displayable_setTitle__Ljava_lang_String_2),
	M("addCommand", "(Ljavax/microedition/lcdui/Command;)V", javax_microedition_lcdui_Displayable_addCommand__Ljavax_microedition_lcdui_Command_2),
	M("removeCommand", "(Ljavax/microedition/lcdui/Command;)V",
		javax_microedition_lcdui_Displayable_removeCommand__Ljavax_microedition_lcdui_Command_2),
	M("setCommandListener", "(Ljavax/microedition/lcdui/CommandListener;)V",
		javax_microedition_lcdui_Displayable_setCommandListener__Ljavax_microedition_lcdui_CommandListener_2),
};
static const uint16_t displayable_refs[] = {
	offsetof(struct javax_microedition_lcdui_Displayable, title), offsetof(struct javax_microedition_lcdui_Displayable, commands),
	offsetof(struct javax_microedition_lcdui_Displayable, listener),
};

RtClass javax_microedition_lcdui_Displayable__class = {
	.name = "javax/microedition/lcdui/Displayable", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct javax_microedition_lcdui_Displayable), .refs = displayable_refs, .nrefs = 3, .methods = displayable_methods,
	.nmethods = sizeof(displayable_methods) / sizeof(displayable_methods[0]), .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Canvas */

void javax_microedition_lcdui_Canvas__init__(jref self) { (void)self; }
void javax_microedition_lcdui_Canvas_repaint__(jref self) { CV(self)->repaint_needed = 1; }

void javax_microedition_lcdui_Canvas_repaint__IIII(jref self, jint x, jint y, jint w, jint h)
{
	if (w > 0 && h > 0) /* the whole screen is repainted: the surface keeps the rest anyway */
		CV(self)->repaint_needed = 1;
	(void)x, (void)y;
}

void javax_microedition_lcdui_Canvas_serviceRepaints__(jref self)
{
	if (self == lcd_current())
		lcd_service_repaints();
}

jint javax_microedition_lcdui_Canvas_getGameAction__I(jref self, jint key) { (void)self; return lcd_game_action(key); }
jint javax_microedition_lcdui_Canvas_getKeyCode__I(jref self, jint action) { (void)self; return lcd_key_code(action); }

jref javax_microedition_lcdui_Canvas_getKeyName__I(jref self, jint key)
{
	const char *name = lcd_key_name(key);
	(void)self;
	if (!name) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "key code");
		return NULL;
	}
	return rt_string_from_utf8(name);
}

void javax_microedition_lcdui_Canvas_setFullScreenMode__Z(jref self, jint on) { CV(self)->full_screen = on; }
static jint canvas_true(jref self) { (void)self; return 1; }
static void canvas_nop(jref self) { (void)self; }
static void canvas_key_nop(jref self, jint key) { (void)self, (void)key; }
static void canvas_pointer_nop(jref self, jint x, jint y) { (void)self, (void)x, (void)y; }

/* The game overrides a pointer method of Canvas (MIDP 2.0 defaults do nothing): the canvas takes pointer events. */
int lcd_canvas_wants_pointer(jref canvas)
{
	static const char *const names[] = {"pointerPressed", "pointerReleased", "pointerDragged"};
	for (int i = 0; i < 3; i++)
		if (rt_find_method(canvas->cls, names[i], "(II)V") != (RtFn)canvas_pointer_nop)
			return 1;
	return 0;
}

static jint canvas_has_pointer(jref self) { return lcd_canvas_wants_pointer(self); }

static const RtMethod canvas_methods[] = {
	M("repaint", "()V", javax_microedition_lcdui_Canvas_repaint__),
	M("repaint", "(IIII)V", javax_microedition_lcdui_Canvas_repaint__IIII),
	M("serviceRepaints", "()V", javax_microedition_lcdui_Canvas_serviceRepaints__),
	M("getGameAction", "(I)I", javax_microedition_lcdui_Canvas_getGameAction__I),
	M("getKeyCode", "(I)I", javax_microedition_lcdui_Canvas_getKeyCode__I),
	M("getKeyName", "(I)Ljava/lang/String;", javax_microedition_lcdui_Canvas_getKeyName__I),
	M("setFullScreenMode", "(Z)V", javax_microedition_lcdui_Canvas_setFullScreenMode__Z),
	M("isDoubleBuffered", "()Z", canvas_true), M("hasRepeatEvents", "()Z", canvas_true),
	M("hasPointerEvents", "()Z", canvas_has_pointer), M("hasPointerMotionEvents", "()Z", canvas_has_pointer),
	M("showNotify", "()V", canvas_nop), M("hideNotify", "()V", canvas_nop),
	M("keyPressed", "(I)V", canvas_key_nop), M("keyReleased", "(I)V", canvas_key_nop), M("keyRepeated", "(I)V", canvas_key_nop),
	M("pointerPressed", "(II)V", canvas_pointer_nop), M("pointerReleased", "(II)V", canvas_pointer_nop),
	M("pointerDragged", "(II)V", canvas_pointer_nop),
};

RtClass javax_microedition_lcdui_Canvas__class = {
	.name = "javax/microedition/lcdui/Canvas", .super = &javax_microedition_lcdui_Displayable__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT, .size = sizeof(struct javax_microedition_lcdui_Canvas),
	.methods = canvas_methods, .nmethods = sizeof(canvas_methods) / sizeof(canvas_methods[0]), .init_state = RT_INIT_DONE,
};

void com_nokia_mid_ui_FullCanvas__init__(jref self) { CV(self)->full_screen = 1; }

RtClass com_nokia_mid_ui_FullCanvas__class = {
	.name = "com/nokia/mid/ui/FullCanvas", .super = &javax_microedition_lcdui_Canvas__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct com_nokia_mid_ui_FullCanvas), .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Command */

void javax_microedition_lcdui_Command__init__Ljava_lang_String_2II(jref self, jref label, jint type, jint priority)
{
	if (rt_nchk(label))
		return;
	if (type < 1 || type > 8) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "command type");
		return;
	}
	CMD(self)->label = label;
	CMD(self)->type = type;
	CMD(self)->priority = priority;
}

jint javax_microedition_lcdui_Command_getCommandType__(jref self) { return CMD(self)->type; }
jref javax_microedition_lcdui_Command_getLabel__(jref self)
{
	lcd_soft_label_read(CMD(self)->type, ((struct java_lang_String *)CMD(self)->label)->length); /* a full-screen game draws it */
	return CMD(self)->label;
}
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
	if (rt_nchk(midlet))
		return NULL;
	if (!the_display) {
		rt_root_add(&the_display);
		the_display = rt_new(&javax_microedition_lcdui_Display__class);
	}
	return the_display;
}

void javax_microedition_lcdui_Display_setCurrent__Ljavax_microedition_lcdui_Displayable_2(jref self, jref d)
{
	(void)self;
	if (d)
		lcd_set_current(d);
}

jref javax_microedition_lcdui_Display_getCurrent__(jref self) { (void)self; return lcd_current(); }

void javax_microedition_lcdui_Display_callSerially__Ljava_lang_Runnable_2(jref self, jref r)
{
	(void)self;
	if (r)
		lcd_call_serially(r);
}

/* No vibrator on a PC: false, as MIDP requires when the device cannot vibrate. */
jint javax_microedition_lcdui_Display_vibrate__I(jref self, jint ms)
{
	(void)self;
	if (ms < 0)
		rt_throw_new(&java_lang_IllegalArgumentException__class, "vibrate duration");
	return 0;
}
static jint display_is_color(jref self) { (void)self; return 1; }
static jint display_num_colors(jref self) { (void)self; return 1 << 24; }
static jint display_num_alpha(jref self) { (void)self; return 256; }

static const RtMethod display_methods[] = {
	M("setCurrent", "(Ljavax/microedition/lcdui/Displayable;)V", javax_microedition_lcdui_Display_setCurrent__Ljavax_microedition_lcdui_Displayable_2),
	M("getCurrent", "()Ljavax/microedition/lcdui/Displayable;", javax_microedition_lcdui_Display_getCurrent__),
	M("callSerially", "(Ljava/lang/Runnable;)V", javax_microedition_lcdui_Display_callSerially__Ljava_lang_Runnable_2),
	M("vibrate", "(I)Z", javax_microedition_lcdui_Display_vibrate__I),
	M("isColor", "()Z", display_is_color), M("numColors", "()I", display_num_colors), M("numAlphaLevels", "()I", display_num_alpha),
};

RtClass javax_microedition_lcdui_Display__class = {
	.name = "javax/microedition/lcdui/Display", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Display), .methods = display_methods,
	.nmethods = sizeof(display_methods) / sizeof(display_methods[0]), .init_state = RT_INIT_DONE,
};
