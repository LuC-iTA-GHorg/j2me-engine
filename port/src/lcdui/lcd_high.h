/*
 * lcd_high.h - layouts of the high-level screens (Screen, Form and its items, List) shared by the classes
 * (lcd_form.c, lcd_list.c) and by the code that draws them and gives them the keys (lcd_high.c).
 * Reliability: certain (own design).
 */
#ifndef J2ME_LCD_HIGH_H
#define J2ME_LCD_HIGH_H

#include "lcdui.h"

struct javax_microedition_lcdui_Screen {
	struct javax_microedition_lcdui_Displayable super;
};

struct javax_microedition_lcdui_Form {
	struct javax_microedition_lcdui_Screen super;
	jref items; /* Vector of Item */
};

struct javax_microedition_lcdui_List {
	struct javax_microedition_lcdui_Screen super;
	jref items;    /* Vector of String */
	jint selected; /* -1: empty */
	jint top;      /* first row on the screen */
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

#define FORM(o) ((struct javax_microedition_lcdui_Form *)(o))
#define LIST(o) ((struct javax_microedition_lcdui_List *)(o))
#define ITEM(o) ((struct javax_microedition_lcdui_Item *)(o))
#define SITEM(o) ((struct javax_microedition_lcdui_StringItem *)(o))
#define TF(o) ((struct javax_microedition_lcdui_TextField *)(o))

extern RtClass javax_microedition_lcdui_Screen__class, javax_microedition_lcdui_Form__class;
extern RtClass javax_microedition_lcdui_List__class, javax_microedition_lcdui_TextField__class;
extern jref javax_microedition_lcdui_List__s_SELECT_1COMMAND;

/* java.util.Vector, which holds the commands and the contents (src/java/ju_vector.c). */
extern RtClass java_util_Vector__class;
void java_util_Vector__init__(jref self);
void java_util_Vector_addElement__Ljava_lang_Object_2(jref self, jref o);
jref java_util_Vector_elementAt__I(jref self, jint i);
jint java_util_Vector_size__(jref self);
jref lcd_new_vector(void); /* lcd_form.c */

#endif
