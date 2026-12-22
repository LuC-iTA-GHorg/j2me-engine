/*
 * lcd_list.c - javax.microedition.lcdui.List of type IMPLICIT: a menu whose choice calls the CommandListener with
 * SELECT_COMMAND. Drawing and keys: lcd_high.c. The types EXCLUSIVE and MULTIPLE are refused with
 * IllegalArgumentException (no known game uses them), and the images of the elements are not drawn.
 * Source: MIDP 2.0 List and Choice (the first element is selected; SELECT_COMMAND: label "", SCREEN, priority 0;
 * IndexOutOfBoundsException for a bad element number). Reliability: certain.
 */
#include "lcd_high.h"

#define M(n, d, f) {n, d, (RtFn)f}

enum { CHOICE_IMPLICIT = 3, COMMAND_SCREEN = 1 };

jref javax_microedition_lcdui_List__s_SELECT_1COMMAND;

extern RtClass javax_microedition_lcdui_Command__class;
void javax_microedition_lcdui_Command__init__Ljava_lang_String_2II(jref self, jref label, jint type, jint priority);

void lcd_list_init(void)
{
	RT_NATIVE_FRAME(F, r, 1, "List.<clinit>");
	rt_root_add(&javax_microedition_lcdui_List__s_SELECT_1COMMAND);
	r[0] = rt_new(&javax_microedition_lcdui_Command__class);
	javax_microedition_lcdui_Command__init__Ljava_lang_String_2II(r[0], rt_string_new(0), COMMAND_SCREEN, 0);
	javax_microedition_lcdui_List__s_SELECT_1COMMAND = r[0];
	rt_leave(&F);
}

void javax_microedition_lcdui_List__init__Ljava_lang_String_2I(jref self, jref title, jint type)
{
	if (type != CHOICE_IMPLICIT) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "List type");
		return;
	}
	RT_NATIVE_FRAME(F, r, 1, "List.<init>");
	r[0] = self;
	((struct javax_microedition_lcdui_Displayable *)self)->title = title;
	LIST(self)->selected = -1;
	jref v = lcd_new_vector();
	LIST(r[0])->items = v;
	rt_leave(&F);
}

jint javax_microedition_lcdui_List_append__Ljava_lang_String_2Ljavax_microedition_lcdui_Image_2(jref self, jref text, jref image)
{
	(void)image;
	if (rt_nchk(text))
		return 0;
	java_util_Vector_addElement__Ljava_lang_Object_2(LIST(self)->items, text);
	if (LIST(self)->selected < 0)
		LIST(self)->selected = 0;
	return java_util_Vector_size__(LIST(self)->items) - 1;
}

void javax_microedition_lcdui_List__init__Ljava_lang_String_2I_3Ljava_lang_String_2_3Ljavax_microedition_lcdui_Image_2(jref self,
	jref title, jint type, jref texts, jref images)
{
	if (rt_nchk(texts))
		return;
	if (images && RT_ALEN(images) != RT_ALEN(texts)) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "List images");
		return;
	}
	RT_NATIVE_FRAME(F, r, 2, "List.<init>");
	r[0] = self;
	r[1] = texts;
	javax_microedition_lcdui_List__init__Ljava_lang_String_2I(self, title, type);
	for (jint i = 0; i < RT_ALEN(r[1]) && !rt_exc; i++)
		javax_microedition_lcdui_List_append__Ljava_lang_String_2Ljavax_microedition_lcdui_Image_2(r[0], RT_ADATA(r[1], jref)[i], NULL);
	rt_leave(&F);
}

/* 1, and IndexOutOfBoundsException, when i is no element of the list. */
static int bad_index(jref self, jint i)
{
	if (i >= 0 && i < java_util_Vector_size__(LIST(self)->items))
		return 0;
	rt_throw_new(&java_lang_IndexOutOfBoundsException__class, "List element");
	return 1;
}

jint javax_microedition_lcdui_List_size__(jref self) { return java_util_Vector_size__(LIST(self)->items); }
jint javax_microedition_lcdui_List_getSelectedIndex__(jref self) { return LIST(self)->selected; }

jref javax_microedition_lcdui_List_getString__I(jref self, jint i)
{
	return bad_index(self, i) ? NULL : java_util_Vector_elementAt__I(LIST(self)->items, i);
}

/* MIDP: on an IMPLICIT list selected = false has no effect. */
void javax_microedition_lcdui_List_setSelectedIndex__IZ(jref self, jint i, jint selected)
{
	if (!bad_index(self, i) && selected)
		LIST(self)->selected = i;
}

static const RtMethod list_methods[] = {
	M("append", "(Ljava/lang/String;Ljavax/microedition/lcdui/Image;)I",
		javax_microedition_lcdui_List_append__Ljava_lang_String_2Ljavax_microedition_lcdui_Image_2),
	M("size", "()I", javax_microedition_lcdui_List_size__),
	M("getSelectedIndex", "()I", javax_microedition_lcdui_List_getSelectedIndex__),
	M("setSelectedIndex", "(IZ)V", javax_microedition_lcdui_List_setSelectedIndex__IZ),
	M("getString", "(I)Ljava/lang/String;", javax_microedition_lcdui_List_getString__I),
};
static const uint16_t list_refs[] = {offsetof(struct javax_microedition_lcdui_List, items)};

RtClass javax_microedition_lcdui_List__class = {
	.name = "javax/microedition/lcdui/List", .super = &javax_microedition_lcdui_Screen__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_List), .refs = list_refs, .nrefs = 1, .methods = list_methods,
	.nmethods = sizeof(list_methods) / sizeof(list_methods[0]), .init_state = RT_INIT_DONE,
};
