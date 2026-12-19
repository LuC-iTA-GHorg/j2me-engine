/*
 * lcd_form.c - the high-level screens of javax.microedition.lcdui that games use for text entry: Screen, Form,
 * Item, StringItem, TextField and the CommandListener interface, plus the commands of a Displayable
 * (addCommand, removeCommand, setCommandListener). The objects keep their contents for the game to read;
 * the runtime does not draw a Form yet: while one is current the screen keeps the last frame of the Canvas and
 * the keys are not delivered (engine docs/LCDUI.md, «High-level screens»).
 * Source: MIDP 2.0 Displayable, Form (append: NullPointerException, IllegalStateException for an item that
 * already belongs to a Form), Item, StringItem, TextField (IllegalArgumentException for maxSize <= 0, an
 * unknown input mode or a text longer than maxSize). Reliability: certain for the API; drawing not done.
 */
#include "lcdui.h"

#define M(n, d, f) {n, d, (RtFn)f}
#define DSP(o) ((struct javax_microedition_lcdui_Displayable *)(o))

struct javax_microedition_lcdui_Screen {
	struct javax_microedition_lcdui_Displayable super;
};

struct javax_microedition_lcdui_Form {
	struct javax_microedition_lcdui_Screen super;
	jref items; /* Vector of Item */
};

struct javax_microedition_lcdui_Item {
	struct java_lang_Object super;
	jref label;
	jref owner; /* the Form it was appended to, or NULL */
};

struct javax_microedition_lcdui_StringItem {
	struct javax_microedition_lcdui_Item super;
	jref text;
};

struct javax_microedition_lcdui_TextField {
	struct javax_microedition_lcdui_Item super;
	jref text; /* never NULL */
	jint max_size, constraints;
};

extern RtClass java_util_Vector__class;
void java_util_Vector__init__(jref self);
void java_util_Vector_addElement__Ljava_lang_Object_2(jref self, jref o);
jint java_util_Vector_size__(jref self);
jint java_util_Vector_indexOf__Ljava_lang_Object_2(jref self, jref o);
jint java_util_Vector_removeElement__Ljava_lang_Object_2(jref self, jref o);
extern RtClass javax_microedition_lcdui_Screen__class, javax_microedition_lcdui_Form__class;
extern RtClass javax_microedition_lcdui_Item__class, javax_microedition_lcdui_StringItem__class;
extern RtClass javax_microedition_lcdui_TextField__class;

#define FORM(o) ((struct javax_microedition_lcdui_Form *)(o))
#define ITEM(o) ((struct javax_microedition_lcdui_Item *)(o))
#define SITEM(o) ((struct javax_microedition_lcdui_StringItem *)(o))
#define TF(o) ((struct javax_microedition_lcdui_TextField *)(o))

static jref new_vector(void)
{
	jref v = rt_new(&java_util_Vector__class);
	java_util_Vector__init__(v);
	return v;
}

/* ---------------------------------------------------------------- commands of a Displayable */

void javax_microedition_lcdui_Displayable_addCommand__Ljavax_microedition_lcdui_Command_2(jref self, jref cmd)
{
	if (rt_nchk(cmd))
		return;
	RT_NATIVE_FRAME(F, r, 2, "Displayable.addCommand");
	r[0] = self;
	r[1] = cmd;
	if (!DSP(r[0])->commands)
		DSP(r[0])->commands = new_vector();
	if (java_util_Vector_indexOf__Ljava_lang_Object_2(DSP(r[0])->commands, r[1]) < 0)
		java_util_Vector_addElement__Ljava_lang_Object_2(DSP(r[0])->commands, r[1]);
	rt_leave(&F);
}

void javax_microedition_lcdui_Displayable_removeCommand__Ljavax_microedition_lcdui_Command_2(jref self, jref cmd)
{
	if (cmd && DSP(self)->commands)
		java_util_Vector_removeElement__Ljava_lang_Object_2(DSP(self)->commands, cmd);
}

void javax_microedition_lcdui_Displayable_setCommandListener__Ljavax_microedition_lcdui_CommandListener_2(jref self, jref l)
{
	DSP(self)->listener = l;
}

RtClass javax_microedition_lcdui_CommandListener__class = {.name = "javax/microedition/lcdui/CommandListener",
	.flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT, .size = sizeof(struct java_lang_Object),
	.init_state = RT_INIT_DONE};

/* ---------------------------------------------------------------- Form */

void javax_microedition_lcdui_Form__init__Ljava_lang_String_2(jref self, jref title)
{
	RT_NATIVE_FRAME(F, r, 1, "Form.<init>");
	r[0] = self;
	DSP(r[0])->title = title;
	jref v = new_vector();
	FORM(r[0])->items = v;
	rt_leave(&F);
}

jint javax_microedition_lcdui_Form_append__Ljavax_microedition_lcdui_Item_2(jref self, jref item)
{
	if (rt_nchk(item))
		return 0;
	if (ITEM(item)->owner) {
		rt_throw_new(&java_lang_IllegalStateException__class, "item already in a Form");
		return 0;
	}
	ITEM(item)->owner = self;
	java_util_Vector_addElement__Ljava_lang_Object_2(FORM(self)->items, item);
	return java_util_Vector_size__(FORM(self)->items) - 1;
}

jint javax_microedition_lcdui_Form_append__Ljava_lang_String_2(jref self, jref str)
{
	if (rt_nchk(str))
		return 0;
	RT_NATIVE_FRAME(F, r, 3, "Form.append");
	r[0] = self;
	r[1] = str;
	r[2] = rt_new(&javax_microedition_lcdui_StringItem__class);
	SITEM(r[2])->text = r[1];
	jint i = javax_microedition_lcdui_Form_append__Ljavax_microedition_lcdui_Item_2(r[0], r[2]);
	rt_leave(&F);
	return i;
}

jint javax_microedition_lcdui_Form_size__(jref self) { return java_util_Vector_size__(FORM(self)->items); }

static const RtMethod form_methods[] = {
	M("append", "(Ljavax/microedition/lcdui/Item;)I", javax_microedition_lcdui_Form_append__Ljavax_microedition_lcdui_Item_2),
	M("append", "(Ljava/lang/String;)I", javax_microedition_lcdui_Form_append__Ljava_lang_String_2),
	M("size", "()I", javax_microedition_lcdui_Form_size__),
};
static const uint16_t form_refs[] = {offsetof(struct javax_microedition_lcdui_Form, items)};

RtClass javax_microedition_lcdui_Screen__class = {
	.name = "javax/microedition/lcdui/Screen", .super = &javax_microedition_lcdui_Displayable__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT, .size = sizeof(struct javax_microedition_lcdui_Screen), .init_state = RT_INIT_DONE,
};

RtClass javax_microedition_lcdui_Form__class = {
	.name = "javax/microedition/lcdui/Form", .super = &javax_microedition_lcdui_Screen__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Form), .refs = form_refs, .nrefs = 1, .methods = form_methods,
	.nmethods = sizeof(form_methods) / sizeof(form_methods[0]), .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Item, StringItem */

jref javax_microedition_lcdui_Item_getLabel__(jref self) { return ITEM(self)->label; }
void javax_microedition_lcdui_Item_setLabel__Ljava_lang_String_2(jref self, jref l) { ITEM(self)->label = l; }

static const RtMethod item_methods[] = {
	M("getLabel", "()Ljava/lang/String;", javax_microedition_lcdui_Item_getLabel__),
	M("setLabel", "(Ljava/lang/String;)V", javax_microedition_lcdui_Item_setLabel__Ljava_lang_String_2),
};
static const uint16_t item_refs[] = {
	offsetof(struct javax_microedition_lcdui_Item, label), offsetof(struct javax_microedition_lcdui_Item, owner),
};

RtClass javax_microedition_lcdui_Item__class = {
	.name = "javax/microedition/lcdui/Item", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct javax_microedition_lcdui_Item), .refs = item_refs, .nrefs = 2, .methods = item_methods,
	.nmethods = sizeof(item_methods) / sizeof(item_methods[0]), .init_state = RT_INIT_DONE,
};

void javax_microedition_lcdui_StringItem__init__Ljava_lang_String_2Ljava_lang_String_2(jref self, jref label, jref text)
{
	ITEM(self)->label = label;
	SITEM(self)->text = text;
}

jref javax_microedition_lcdui_StringItem_getText__(jref self) { return SITEM(self)->text; }

static const RtMethod string_item_methods[] = {M("getText", "()Ljava/lang/String;", javax_microedition_lcdui_StringItem_getText__)};
static const uint16_t string_item_refs[] = {offsetof(struct javax_microedition_lcdui_StringItem, text)};

RtClass javax_microedition_lcdui_StringItem__class = {
	.name = "javax/microedition/lcdui/StringItem", .super = &javax_microedition_lcdui_Item__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_StringItem), .refs = string_item_refs, .nrefs = 1,
	.methods = string_item_methods, .nmethods = 1, .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- TextField */

void javax_microedition_lcdui_TextField__init__Ljava_lang_String_2Ljava_lang_String_2II(jref self, jref label, jref text,
	jint max_size, jint constraints)
{
	jint mode = constraints & 0xFFFF;
	jint len = text ? ((struct java_lang_String *)text)->length : 0;
	if (max_size <= 0 || mode > 5 || len > max_size) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "TextField size, constraints or text");
		return;
	}
	RT_NATIVE_FRAME(F, r, 2, "TextField.<init>");
	r[0] = self;
	r[1] = label;
	jref t = text ? text : rt_string_new(0);
	ITEM(r[0])->label = r[1];
	TF(r[0])->text = t;
	TF(r[0])->max_size = max_size;
	TF(r[0])->constraints = constraints;
	rt_leave(&F);
}

jref javax_microedition_lcdui_TextField_getString__(jref self) { return TF(self)->text; }
jint javax_microedition_lcdui_TextField_size__(jref self) { return ((struct java_lang_String *)TF(self)->text)->length; }
jint javax_microedition_lcdui_TextField_getMaxSize__(jref self) { return TF(self)->max_size; }
jint javax_microedition_lcdui_TextField_getConstraints__(jref self) { return TF(self)->constraints; }

static const RtMethod text_field_methods[] = {
	M("getString", "()Ljava/lang/String;", javax_microedition_lcdui_TextField_getString__),
	M("size", "()I", javax_microedition_lcdui_TextField_size__),
	M("getMaxSize", "()I", javax_microedition_lcdui_TextField_getMaxSize__),
	M("getConstraints", "()I", javax_microedition_lcdui_TextField_getConstraints__),
};
static const uint16_t text_field_refs[] = {offsetof(struct javax_microedition_lcdui_TextField, text)};

RtClass javax_microedition_lcdui_TextField__class = {
	.name = "javax/microedition/lcdui/TextField", .super = &javax_microedition_lcdui_Item__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_TextField), .refs = text_field_refs, .nrefs = 1,
	.methods = text_field_methods, .nmethods = sizeof(text_field_methods) / sizeof(text_field_methods[0]),
	.init_state = RT_INIT_DONE,
};
