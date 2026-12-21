/*
 * lcd_raster.c - drawing on an LcdSurface: filled rectangles, lines (solid or dotted), image copies with
 * alpha blending and single logical pixels with a sub-pixel mask. Coordinates are logical pixels; each one
 * covers scale x scale pixels of the surface, so a drawing at scale 2 is the same picture as at scale 1 with
 * every pixel doubled, except for images (which bring their own HD pixels) and glyphs (lcd_cell masks).
 * Source: MIDP 2.0 Graphics (pixel coverage of lines and rectangles; DOTTED is implementation defined: here one
 * pixel on, one off). Reliability: certain.
 */
#include "lcdui.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int lcd_surface_alloc(LcdSurface *s, int w, int h, int scale, uint32_t fill)
{
	size_t n = (size_t)w * (size_t)scale * (size_t)h * (size_t)scale;
	s->w = w;
	s->h = h;
	s->scale = scale;
	s->px = malloc(n ? n * sizeof(uint32_t) : sizeof(uint32_t));
	if (!s->px)
		return -1;
	for (size_t i = 0; i < n; i++)
		s->px[i] = fill;
	return 0;
}

void lcd_surface_free(LcdSurface *s)
{
	free(s->px);
	s->px = NULL;
	s->w = s->h = 0;
}

static uint32_t blend(uint32_t dst, uint32_t src)
{
	uint32_t a = src >> 24;
	if (a == 255)
		return src;
	if (a == 0)
		return dst;
	uint32_t da = dst >> 24, oa = a + da * (255 - a) / 255;
	uint32_t out = oa << 24;
	for (int sh = 0; sh <= 16; sh += 8) {
		uint32_t sc = src >> sh & 255, dc = dst >> sh & 255;
		uint32_t c = oa ? (sc * a + dc * da * (255 - a) / 255) / oa : 0;
		out |= (c > 255 ? 255 : c) << sh;
	}
	return out;
}

void lcd_fill(LcdSurface *s, const LcdClip *c, int x, int y, int w, int h, uint32_t argb)
{
	int x0 = x > c->x0 ? x : c->x0, y0 = y > c->y0 ? y : c->y0;
	int x1 = x + w < c->x1 ? x + w : c->x1, y1 = y + h < c->y1 ? y + h : c->y1;
	if (w <= 0 || h <= 0 || x0 >= x1 || y0 >= y1)
		return;
	int k = s->scale, pitch = s->w * k;
	for (int py = y0 * k; py < y1 * k; py++) {
		uint32_t *row = s->px + (size_t)py * (size_t)pitch;
		for (int px = x0 * k; px < x1 * k; px++)
			row[px] = argb;
	}
}

static void plot(LcdSurface *s, const LcdClip *c, int x, int y, uint32_t argb)
{
	if (x >= c->x0 && x < c->x1 && y >= c->y0 && y < c->y1)
		lcd_fill(s, c, x, y, 1, 1, argb);
}

/* Bresenham, both end points included; a dotted line draws every other pixel of the walk. */
void lcd_line(LcdSurface *s, const LcdClip *c, int x0, int y0, int x1, int y1, uint32_t argb, int dotted)
{
	int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
	int err = dx + dy, n = 0;
	if (y0 == y1 && !dotted) {
		lcd_fill(s, c, x0 < x1 ? x0 : x1, y0, dx + 1, 1, argb);
		return;
	}
	if (x0 == x1 && !dotted) {
		lcd_fill(s, c, x0, y0 < y1 ? y0 : y1, 1, -dy + 1, argb);
		return;
	}
	for (;;) {
		if (!dotted || (n & 1) == 0)
			plot(s, c, x0, y0, argb);
		n++;
		if (x0 == x1 && y0 == y1)
			break;
		int e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
}

/* A pixel is filled when its centre lies inside the triangle, left and top edges included, right and bottom
 * edges excluded (the rule of java.awt fillPolygon); a triangle with no area fills nothing. */
void lcd_triangle(LcdSurface *s, const LcdClip *c, const int *xs, const int *ys, uint32_t argb)
{
	int top = ys[0] < ys[1] ? ys[0] : ys[1], bot = ys[0] > ys[1] ? ys[0] : ys[1];
	top = ys[2] < top ? ys[2] : top;
	bot = ys[2] > bot ? ys[2] : bot;
	if (top < c->y0)
		top = c->y0;
	if (bot > c->y1)
		bot = c->y1;
	for (int y = top; y < bot; y++) {
		double yc = y + 0.5, cut[3];
		int n = 0;
		for (int i = 0; i < 3; i++) {
			int a = i, b = (i + 1) % 3;
			if ((yc >= ys[a] && yc < ys[b]) || (yc >= ys[b] && yc < ys[a]))
				cut[n++] = xs[a] + (yc - ys[a]) * (xs[b] - xs[a]) / (double)(ys[b] - ys[a]);
		}
		if (n != 2)
			continue;
		double l = cut[0] < cut[1] ? cut[0] : cut[1], r = cut[0] < cut[1] ? cut[1] : cut[0];
		int x0 = (int)ceil(l - 0.5), x1 = (int)ceil(r - 0.5);
		lcd_fill(s, c, x0, y, x1 - x0, 1, argb);
	}
}

void lcd_blit(LcdSurface *dst, const LcdClip *c, const LcdSurface *src, int sx, int sy, int w, int h, int x, int y)
{
	if (x < c->x0) { sx += c->x0 - x; w -= c->x0 - x; x = c->x0; }
	if (y < c->y0) { sy += c->y0 - y; h -= c->y0 - y; y = c->y0; }
	if (x + w > c->x1)
		w = c->x1 - x;
	if (y + h > c->y1)
		h = c->y1 - y;
	if (w <= 0 || h <= 0)
		return;
	int k = dst->scale, ks = src->scale, dp = dst->w * k, sp = src->w * ks;
	for (int py = 0; py < h * k; py++) {
		uint32_t *d = dst->px + (size_t)(y * k + py) * (size_t)dp + (size_t)x * k;
		const uint32_t *srow = src->px + (size_t)((sy * k + py) * ks / k) * (size_t)sp;
		for (int px = 0; px < w * k; px++) {
			uint32_t v = srow[(sx * k + px) * ks / k];
			d[px] = blend(d[px], v);
		}
	}
}

void lcd_cell(LcdSurface *s, const LcdClip *c, int x, int y, uint32_t argb, uint32_t mask)
{
	if (x < c->x0 || x >= c->x1 || y < c->y0 || y >= c->y1)
		return;
	int k = s->scale, pitch = s->w * k;
	for (int j = 0; j < k; j++)
		for (int i = 0; i < k; i++)
			if (mask >> (j * k + i) & 1)
				s->px[(size_t)(y * k + j) * (size_t)pitch + (size_t)(x * k + i)] = argb;
}

/* Source position (in pixels of a region of rw x rh) of the pixel (u, v) of the region drawn with transform t. */
static void untransform(int t, int u, int v, int rw, int rh, int *a, int *b)
{
	switch (t) {
	case 1: *a = u; *b = rh - 1 - v; break;              /* TRANS_MIRROR_ROT180 */
	case 2: *a = rw - 1 - u; *b = v; break;              /* TRANS_MIRROR */
	case 3: *a = rw - 1 - u; *b = rh - 1 - v; break;     /* TRANS_ROT180 */
	case 4: *a = v; *b = u; break;                       /* TRANS_MIRROR_ROT270 */
	case 5: *a = v; *b = rh - 1 - u; break;              /* TRANS_ROT90 */
	case 6: *a = rw - 1 - v; *b = u; break;              /* TRANS_ROT270 */
	case 7: *a = rw - 1 - v; *b = rh - 1 - u; break;     /* TRANS_MIRROR_ROT90 */
	default: *a = u; *b = v; break;                      /* TRANS_NONE */
	}
}

void lcd_blit_transform(LcdSurface *dst, const LcdClip *c, const LcdSurface *src, int sx, int sy, int w, int h, int t,
	int x, int y)
{
	int tw = (t & 4) ? h : w, th = (t & 4) ? w : h;
	int x0 = x > c->x0 ? x : c->x0, y0 = y > c->y0 ? y : c->y0;
	int x1 = x + tw < c->x1 ? x + tw : c->x1, y1 = y + th < c->y1 ? y + th : c->y1;
	if (x0 >= x1 || y0 >= y1)
		return;
	int k = dst->scale, ks = src->scale, dp = dst->w * k, sp = src->w * ks;
	for (int py = y0 * k; py < y1 * k; py++) {
		uint32_t *d = dst->px + (size_t)py * (size_t)dp;
		for (int px = x0 * k; px < x1 * k; px++) {
			int a, b;
			untransform(t, px - x * k, py - y * k, w * k, h * k, &a, &b);
			uint32_t v = src->px[(size_t)((sy * k + b) * ks / k) * (size_t)sp + (size_t)((sx * k + a) * ks / k)];
			d[px] = blend(d[px], v);
		}
	}
}
