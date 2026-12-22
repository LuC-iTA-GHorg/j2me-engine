/*
 * lcd_font.c - javax.microedition.lcdui.Font on the built-in bitmap font (lcd_glyphs.c): metrics of the three
 * sizes, bold (one more column of ink and advance), underline, and drawing with the text anchors. On the HD
 * target (scale 2) every glyph is enlarged with Scale2x, so diagonals are smoother than doubled pixels while the
 * metrics stay those of the logical screen. FACE_MONOSPACE gives every character the same advance (the glyph is
 * centred in it); the other faces are proportional. Italic is drawn upright. The three sizes use the same glyphs
 * with different line heights (table below).
 * Source: MIDP 2.0 Font and Graphics (constants, anchors: VCENTER is not allowed for text).
 * Reliability: certain (own design; heights and monospace advances measured on the emulator, see the table).
 */
#include "lcdui.h"

#include <string.h>

#define M(n, d, f) {n, d, (RtFn)f}

enum { FACE_SYSTEM = 0, FACE_MONOSPACE = 32, FACE_PROPORTIONAL = 64 };
enum { STYLE_BOLD = 1, STYLE_ITALIC = 2, STYLE_UNDERLINED = 4 };
enum { SIZE_MEDIUM = 0, SIZE_SMALL = 8, SIZE_LARGE = 16 };

struct javax_microedition_lcdui_Font {
	struct java_lang_Object super;
	jint face, style, size;
};

extern RtClass javax_microedition_lcdui_Font__class;
#define FT(o) ((struct javax_microedition_lcdui_Font *)(o))

static jref cache[3][3][8]; /* face, size, style */
static int rooted;

/* Line metrics in logical pixels, [small screen 0, 1, 2][monospace][size: small, medium, large]: height, baseline and, for
 * monospace, the advance of every character. Measured on a MIDP emulator at 240x320 and 176x208, so that text
 * wraps and lines are spaced as there: "small screen" 1 means below 220 pixels. 2, up to 128x128, is not measured: own
 * choice, the tallest lines that fit the layout of a game made for it (Bounce: 12 rows for a line of SMALL text). */
static const uint8_t metrics[3][2][3][3] = {
	{{{18, 14, 0}, {20, 16, 0}, {23, 18, 0}}, {{18, 14, 8}, {21, 16, 9}, {24, 18, 10}}},
	{{{16, 13, 0}, {18, 14, 0}, {20, 16, 0}}, {{17, 13, 7}, {18, 14, 8}, {21, 16, 9}}},
	{{{14, 11, 0}, {16, 13, 0}, {19, 15, 0}}, {{14, 11, 7}, {16, 13, 8}, {19, 15, 9}}},
};

static const uint8_t *metric(jref f)
{
	int small = lcd_cfg.width <= 128 && lcd_cfg.height <= 128 ? 2 : (lcd_cfg.width < lcd_cfg.height ? lcd_cfg.width : lcd_cfg.height) < 220;
	int size = f ? FT(f)->size : SIZE_MEDIUM, mono = f && FT(f)->face == FACE_MONOSPACE;
	return metrics[small][mono][size == SIZE_SMALL ? 0 : size == SIZE_MEDIUM ? 1 : 2];
}

static int bold(jref f) { return f && (FT(f)->style & STYLE_BOLD); }
static int pad_top(jref f) { return metric(f)[1] - LCD_GLYPH_BASE; }

static int lcd_font_height(jref f) { return metric(f)[0]; }
static int lcd_font_baseline(jref f) { return metric(f)[1]; }

static int advance(jref f, const LcdGlyph *g) { return metric(f)[2] ? metric(f)[2] : g->width + bold(f); }

int lcd_font_chars_width(jref f, const jchar *s, int n)
{
	int w = 0;
	for (int i = 0; i < n; i++)
		w += advance(f, lcd_glyph(s[i]));
	return w;
}

static int half(int v) { return v >= 0 ? v / 2 : -((1 - v) / 2); } /* floor(v / 2), also below 0 */

/* Ink of the glyph at sub-pixel (hx, hy) of a k x k enlarged cell grid (k = 1, 2 or 4): Scale2x of the grid at k / 2,
 * so 4 is Scale2x applied twice (Scale4x), as for the images. */
static int ink(const LcdGlyph *g, int hx, int hy, int k)
{
	if (k == 1)
		return hx >= 0 && hy >= 0 && hy < LCD_GLYPH_ROWS && hx < 16 && (g->rows[hy] >> hx & 1);
	int x = half(hx), y = half(hy), n = k / 2, e = ink(g, x, y, n);
	int b = ink(g, x, y - 1, n), d = ink(g, x - 1, y, n), f = ink(g, x + 1, y, n), h = ink(g, x, y + 1, n);
	int right = hx & 1, down = hy & 1;
	if (!down && !right)
		return d == b && b != f && d != h ? d : e;
	if (!down)
		return b == f && b != d && f != h ? f : e;
	if (!right)
		return d == h && d != b && h != f ? d : e;
	return h == f && d != h && b != f ? f : e;
}

static void draw_glyph(LcdSurface *s, const LcdClip *c, const LcdGlyph *g, int x, int y, uint32_t argb, int b)
{
	int k = s->scale;
	for (int gy = 0; gy < LCD_GLYPH_ROWS; gy++)
		for (int gx = 0; gx < g->width + b; gx++) {
			uint32_t mask = 0;
			for (int j = 0; j < k; j++)
				for (int i = 0; i < k; i++) {
					int hx = gx * k + i, on = ink(g, hx, gy * k + j, k) || (b && hx >= 1 && ink(g, hx - k / 2 - (k == 1), gy * k + j, k));
					mask |= (uint32_t)on << (j * k + i);
				}
			if (mask)
				lcd_cell(s, c, x + gx, y + gy, argb, mask);
		}
}

void lcd_font_draw(jref g, jref f, const jchar *s, int n, int x, int y, int anchor)
{
	int w = lcd_font_chars_width(f, s, n), hz, vt;
	if (lcd_anchor_parts(anchor, LCD_BASELINE, &hz, &vt) != 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "anchor");
		return;
	}
	x += LCD_GR(g)->tx - (hz == LCD_HCENTER ? w / 2 : hz == LCD_RIGHT ? w : 0);
	y += LCD_GR(g)->ty - (vt == LCD_BASELINE ? lcd_font_baseline(f) : vt == LCD_BOTTOM ? lcd_font_height(f) : 0);
	LcdClip c;
	lcd_graphics_clip(g, &c);
	uint32_t argb = 0xFF000000u | (uint32_t)LCD_GR(g)->color;
	int top = y + pad_top(f), pen = x;
	for (int i = 0; i < n; i++) {
		const LcdGlyph *gl = lcd_glyph(s[i]);
		int adv = advance(f, gl), ink_w = gl->width - 1 + bold(f);
		draw_glyph(LCD_GR(g)->target, &c, gl, pen + (metric(f)[2] ? (adv - ink_w) / 2 : 0), top, argb, bold(f));
		pen += adv;
	}
	if (f && (FT(f)->style & STYLE_UNDERLINED))
		lcd_fill(LCD_GR(g)->target, &c, x, top + LCD_GLYPH_BASE, w, 1, argb);
}

/* ---------------------------------------------------------------- the Java class */

static int index_of(jint v, jint a, jint b, jint c) { return v == a ? 0 : v == b ? 1 : v == c ? 2 : -1; }

jref javax_microedition_lcdui_Font_getFont__III(jint face, jint style, jint size)
{
	int fi = index_of(face, FACE_SYSTEM, FACE_MONOSPACE, FACE_PROPORTIONAL), si = index_of(size, SIZE_MEDIUM, SIZE_SMALL, SIZE_LARGE);
	if (fi < 0 || si < 0 || style < 0 || style > 7) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "font face, style or size");
		return NULL;
	}
	if (!rooted) {
		rooted = 1;
		rt_root_range(&cache[0][0][0], 3 * 3 * 8);
	}
	jref *slot = &cache[fi][si][style];
	if (!*slot) {
		jref f = rt_new(&javax_microedition_lcdui_Font__class);
		FT(f)->face = face;
		FT(f)->style = style;
		FT(f)->size = size;
		*slot = f;
	}
	return *slot;
}

jref javax_microedition_lcdui_Font_getDefaultFont__(void) { return javax_microedition_lcdui_Font_getFont__III(FACE_SYSTEM, 0, SIZE_MEDIUM); }

/* MIDP 2.0: FONT_STATIC_TEXT (0) and FONT_INPUT_TEXT (1) select the font of those items; any other value is an
 * IllegalArgumentException. Both are the default font here, as no item draws with a font of its own. */
jref javax_microedition_lcdui_Font_getFont__I(jint specifier)
{
	if (specifier != 0 && specifier != 1) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "font specifier");
		return NULL;
	}
	return javax_microedition_lcdui_Font_getDefaultFont__();
}
jint javax_microedition_lcdui_Font_getHeight__(jref self) { return lcd_font_height(self); }
jint javax_microedition_lcdui_Font_getBaselinePosition__(jref self) { return lcd_font_baseline(self); }
jint javax_microedition_lcdui_Font_getFace__(jref self) { return FT(self)->face; }
jint javax_microedition_lcdui_Font_getStyle__(jref self) { return FT(self)->style; }
jint javax_microedition_lcdui_Font_getSize__(jref self) { return FT(self)->size; }
jint javax_microedition_lcdui_Font_isBold__(jref self) { return bold(self); }
jint javax_microedition_lcdui_Font_charWidth__C(jref self, jint c) { return advance(self, lcd_glyph(c)); }

jint javax_microedition_lcdui_Font_stringWidth__Ljava_lang_String_2(jref self, jref s)
{
	return rt_nchk(s) ? 0 : lcd_font_chars_width(self, RT_STR_CHARS(s), RT_STR_LEN(s));
}

jint javax_microedition_lcdui_Font_substringWidth__Ljava_lang_String_2II(jref self, jref s, jint off, jint n)
{
	if (rt_nchk(s))
		return 0;
	if (off < 0 || n < 0 || off > RT_STR_LEN(s) - n) {
		rt_throw_new(&java_lang_StringIndexOutOfBoundsException__class, "substringWidth range");
		return 0;
	}
	return lcd_font_chars_width(self, RT_STR_CHARS(s) + off, n);
}

static const RtMethod font_methods[] = {
	M("getHeight", "()I", javax_microedition_lcdui_Font_getHeight__),
	M("getBaselinePosition", "()I", javax_microedition_lcdui_Font_getBaselinePosition__),
	M("getFace", "()I", javax_microedition_lcdui_Font_getFace__),
	M("getStyle", "()I", javax_microedition_lcdui_Font_getStyle__),
	M("getSize", "()I", javax_microedition_lcdui_Font_getSize__),
	M("isBold", "()Z", javax_microedition_lcdui_Font_isBold__),
	M("charWidth", "(C)I", javax_microedition_lcdui_Font_charWidth__C),
	M("stringWidth", "(Ljava/lang/String;)I", javax_microedition_lcdui_Font_stringWidth__Ljava_lang_String_2),
	M("substringWidth", "(Ljava/lang/String;II)I", javax_microedition_lcdui_Font_substringWidth__Ljava_lang_String_2II),
};

RtClass javax_microedition_lcdui_Font__class = {
	.name = "javax/microedition/lcdui/Font", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct javax_microedition_lcdui_Font), .methods = font_methods,
	.nmethods = sizeof(font_methods) / sizeof(font_methods[0]), .init_state = RT_INIT_DONE,
};
