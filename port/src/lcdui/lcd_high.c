/*
 * lcd_high.c - draws the high-level screens (List, Form) and gives them the keys, as a phone does with its own look:
 * title bar, the elements or the wrapped text, and the labels of the two soft keys (docs/LCDUI.md, section 10).
 *   up, down     select an element of a List (from the last to the first and back), scroll the text of a Form
 *   left soft    the positive command (SCREEN, OK, HELP, ITEM) of lowest priority number; on a List without one, select
 *   right soft   the negative command (BACK, CANCEL, STOP, EXIT) of lowest priority number
 *   fire, yes    SELECT_COMMAND on a List, the positive command on a Form
 * A phone shows further commands in a menu; here only the first of each side can be reached. A TextField shows its text
 * and cannot be edited. Source: MIDP 2.0 (Command types and priorities, List.SELECT_COMMAND). Reliability: certain for
 * the commands; the look is own design (MIDP leaves it to the phone).
 */
#include "lcd_high.h"

enum { INK = 0x000000, PAPER = 0xFFFFFF, BAR = 0x1F3F7F, SOFT_BAR = 0xD8DEE8, THUMB = 0x7F8FAF };
enum { PAD = 2, SCROLL_W = 3 };
enum { FACE_SYSTEM = 0, STYLE_PLAIN = 0, STYLE_BOLD = 1, SIZE_SMALL = 8 };

jref javax_microedition_lcdui_Font_getFont__III(jint face, jint style, jint size);
jint javax_microedition_lcdui_Font_getHeight__(jref self);
jref javax_microedition_lcdui_Command_getLabel__(jref self);
jint javax_microedition_lcdui_Command_getCommandType__(jref self);
jint javax_microedition_lcdui_Command_getPriority__(jref self);

#define DSP(o) ((struct javax_microedition_lcdui_Displayable *)(o))

typedef struct { jref g, font, bold; int w, h, row, rows; } View; /* row: height of a line; rows: lines between the bars */

static int dirty;                  /* the current screen must be drawn */
static int form_first, form_max;   /* Form: first line on the screen, and its largest value */

int lcd_high_is(jref d) { return d && rt_is_assignable(d->cls, &javax_microedition_lcdui_Screen__class); }
static int is_list(jref d) { return rt_is_assignable(d->cls, &javax_microedition_lcdui_List__class); }

void lcd_high_show(void)
{
	dirty = 1;
	form_first = 0;
}

/* ---------------------------------------------------------------- commands */

/* The command of the left (positive) or right soft key, or NULL. */
static jref soft_command(jref d, int positive)
{
	jref best = NULL, v = DSP(d)->commands;
	for (jint i = 0; v && i < java_util_Vector_size__(v); i++) {
		jref c = java_util_Vector_elementAt__I(v, i);
		if (lcd_soft_positive(javax_microedition_lcdui_Command_getCommandType__(c)) == positive &&
		    (!best || javax_microedition_lcdui_Command_getPriority__(c) < javax_microedition_lcdui_Command_getPriority__(best)))
			best = c;
	}
	return best;
}

static void run_command(jref d, jref cmd)
{
	jref l = DSP(d)->listener;
	if (!l || !cmd)
		return;
	RT_NATIVE_FRAME(F, r, 3, "CommandListener.commandAction");
	r[0] = d;
	r[1] = cmd;
	r[2] = l;
	((void (*)(jref, jref, jref))rt_find_method(l->cls, "commandAction",
		"(Ljavax/microedition/lcdui/Command;Ljavax/microedition/lcdui/Displayable;)V"))(l, cmd, d);
	if (rt_exc)
		rt_report_uncaught("commandAction");
	rt_leave(&F);
}

/* ---------------------------------------------------------------- drawing */

static void box(const View *v, int x, int y, int w, int h, uint32_t rgb)
{
	LcdClip c;
	lcd_graphics_clip(v->g, &c);
	lcd_fill(LCD_GR(v->g)->target, &c, x, y, w, h, 0xFF000000u | rgb);
}

static void text(const View *v, jref font, jref str, int x, int y, int anchor, jint rgb)
{
	LCD_GR(v->g)->color = rgb;
	if (str)
		lcd_font_draw(v->g, font, RT_STR_CHARS(str), RT_STR_LEN(str), x, y, anchor);
}

/* One line of s from `from`: returns its end, *next where the following line starts. Breaks at spaces and '\n'. */
static int wrap(const View *v, const jchar *s, int n, int from, int *next)
{
	int space = -1, room = v->w - 2 * PAD - SCROLL_W;
	for (int i = from; i < n; i++) {
		if (s[i] == '\n')
			return *next = i + 1, i;
		if (s[i] == ' ')
			space = i;
		room -= lcd_font_chars_width(v->font, s + i, 1);
		if (room < 0 && i > from) {
			*next = space >= 0 ? space + 1 : i;
			return space >= 0 ? space : i;
		}
	}
	return *next = n;
}

/* Draws the lines of str that are on the screen; line is the number of its first one, returns that of the next text. */
static int paragraph(const View *v, jref font, jref str, int line)
{
	const jchar *s = str ? RT_STR_CHARS(str) : NULL;
	int n = str ? RT_STR_LEN(str) : 0;
	LCD_GR(v->g)->color = INK;
	for (int from = 0, next; from < n; from = next, line++) {
		int end = wrap(v, s, n, from, &next), at = line - form_first;
		if (at >= 0 && at < v->rows)
			lcd_font_draw(v->g, font, s + from, end - from, PAD, v->row * (at + 1), LCD_TOP | LCD_LEFT);
	}
	return line;
}

static void scroll_bar(const View *v, int first, int total)
{
	int track = v->rows * v->row;
	if (total > v->rows)
		box(v, v->w - SCROLL_W, v->row + track * first / total, SCROLL_W, track * v->rows / total, THUMB);
}

static void draw_form(const View *v, jref form)
{
	int line = 0;
	for (jint i = 0; i < java_util_Vector_size__(FORM(form)->items); i++) {
		jref it = java_util_Vector_elementAt__I(FORM(form)->items, i);
		int field = rt_is_assignable(it->cls, &javax_microedition_lcdui_TextField__class);
		line = paragraph(v, v->bold, ITEM(it)->label, line);
		line = paragraph(v, v->font, field ? TF(it)->text : SITEM(it)->text, line);
	}
	form_max = line > v->rows ? line - v->rows : 0;
	scroll_bar(v, form_first, line);
}

static void draw_list(const View *v, jref list)
{
	struct javax_microedition_lcdui_List *l = LIST(list);
	jint n = java_util_Vector_size__(l->items);
	if (l->selected < l->top)
		l->top = l->selected < 0 ? 0 : l->selected;
	if (l->selected >= l->top + v->rows)
		l->top = l->selected - v->rows + 1;
	for (jint i = l->top; i < n && i < l->top + v->rows; i++) {
		int y = v->row * (i - l->top + 1);
		if (i == l->selected)
			box(v, 0, y, v->w - (n > v->rows ? SCROLL_W + 1 : 0), v->row, BAR);
		text(v, v->font, java_util_Vector_elementAt__I(l->items, i), PAD, y, LCD_TOP | LCD_LEFT, i == l->selected ? PAPER : INK);
	}
	scroll_bar(v, l->top, n);
}

static void draw_soft_keys(const View *v, jref d)
{
	static const jchar select[] = {'S', 'e', 'l', 'e', 'c', 't'};
	jref left = soft_command(d, 1), right = soft_command(d, 0);
	int y = v->h - v->row;
	box(v, 0, y, v->w, v->row, SOFT_BAR);
	if (left)
		text(v, v->font, javax_microedition_lcdui_Command_getLabel__(left), PAD, y, LCD_TOP | LCD_LEFT, INK);
	else if (is_list(d)) {
		LCD_GR(v->g)->color = INK;
		lcd_font_draw(v->g, v->font, select, sizeof select / sizeof select[0], PAD, y, LCD_TOP | LCD_LEFT);
	}
	if (right)
		text(v, v->font, javax_microedition_lcdui_Command_getLabel__(right), v->w - PAD, y, LCD_TOP | LCD_RIGHT, INK);
}

int lcd_high_paint(jref d, jref g)
{
	if (!dirty || !lcd_high_is(d))
		return 0;
	dirty = 0;
	lcd_graphics_reset(g, lcd_cfg.width, lcd_cfg.height);
	View v = {.g = g, .w = lcd_cfg.width, .h = lcd_cfg.height};
	v.font = javax_microedition_lcdui_Font_getFont__III(FACE_SYSTEM, STYLE_PLAIN, SIZE_SMALL);
	v.bold = javax_microedition_lcdui_Font_getFont__III(FACE_SYSTEM, STYLE_BOLD, SIZE_SMALL);
	v.row = javax_microedition_lcdui_Font_getHeight__(v.font);
	v.rows = v.h / v.row - 2;
	box(&v, 0, 0, v.w, v.h, PAPER);
	box(&v, 0, 0, v.w, v.row, BAR);
	text(&v, v.bold, DSP(d)->title, v.w / 2, 0, LCD_TOP | LCD_HCENTER, PAPER);
	if (is_list(d))
		draw_list(&v, d);
	else if (rt_is_assignable(d->cls, &javax_microedition_lcdui_Form__class))
		draw_form(&v, d);
	draw_soft_keys(&v, d);
	return 1;
}

/* ---------------------------------------------------------------- keys */

static void move(jref d, int step)
{
	if (is_list(d)) {
		jint n = java_util_Vector_size__(LIST(d)->items);
		if (n > 0)
			LIST(d)->selected = (LIST(d)->selected + step + n) % n;
	} else if (form_first + step >= 0 && form_first + step <= form_max) {
		form_first += step;
	}
	dirty = 1;
}

void lcd_high_key(jref d, int type, int key)
{
	if (type == LCD_EV_RELEASE)
		return;
	if (key == LCD_KEY_UP || key == LCD_KEY_DOWN) {
		move(d, key == LCD_KEY_UP ? -1 : 1);
		return;
	}
	if (type != LCD_EV_PRESS)
		return;
	jref positive = soft_command(d, 1);
	int list = is_list(d) && LIST(d)->selected >= 0, fire = key == LCD_KEY_SELECT || key == LCD_KEY_YES;
	if (key == LCD_KEY_SOFT2)
		run_command(d, soft_command(d, 0));
	else if (list && (fire || (key == LCD_KEY_SOFT1 && !positive)))
		run_command(d, javax_microedition_lcdui_List__s_SELECT_1COMMAND);
	else if (fire || key == LCD_KEY_SOFT1)
		run_command(d, positive);
}
