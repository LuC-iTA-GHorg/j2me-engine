/*
 * icon_image.c - square icons from a game icon: Scale3x and Scale2x enlargement, alpha-weighted box reduction.
 * See icon_image.h.
 *
 * Source: the Scale2x/Scale3x algorithms (Andrea Mazzoleni, AdvanceMAME, scale2x.it): every pixel becomes 3x3
 * pixels, a corner copies a neighbor when two perpendicular neighbors agree and differ from the opposite ones, an
 * edge cell does the same with one more condition on the corner pixels. Scale2x is the one of the M3G module.
 * Reliability: certain.
 */
#include "icon_image.h"
#include "m3g.h"

#include <stdlib.h>
#include <string.h>

static uint32_t px(const uint8_t *rgba, int w, int h, int x, int y)
{
	uint32_t v;
	x = x < 0 ? 0 : (x >= w ? w - 1 : x);
	y = y < 0 ? 0 : (y >= h ? h - 1 : y);
	memcpy(&v, rgba + ((size_t)y * (size_t)w + (size_t)x) * 4, 4);
	return v;
}

/* The nine output cells of pixel e with neighbors a b c / d e f / g h i (AdvMAME3x rules). */
static void cells3(const uint32_t n[9], uint32_t o[9])
{
	uint32_t a = n[0], b = n[1], c = n[2], d = n[3], e = n[4], f = n[5], g = n[6], h = n[7], i = n[8];
	int db = d == b && b != f && d != h, bf = b == f && b != d && f != h;
	int dh = d == h && d != b && h != f, hf = h == f && d != h && b != f;
	o[0] = db ? d : e;
	o[1] = (db && e != c) || (bf && e != a) ? b : e;
	o[2] = bf ? f : e;
	o[3] = (db && e != g) || (dh && e != a) ? d : e;
	o[4] = e;
	o[5] = (bf && e != i) || (hf && e != c) ? f : e;
	o[6] = dh ? d : e;
	o[7] = (dh && e != i) || (hf && e != g) ? h : e;
	o[8] = hf ? f : e;
}

/* Scale3x (AdvMAME3x) enlargement of an RGBA image: out must hold (3w)*(3h)*4 bytes. */
static void icon_scale3x(const uint8_t *rgba, int w, int h, uint8_t *out)
{
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			uint32_t n[9], o[9];
			for (int k = 0; k < 9; k++)
				n[k] = px(rgba, w, h, x + k % 3 - 1, y + k / 3 - 1);
			cells3(n, o);
			for (int k = 0; k < 9; k++) {
				size_t at = ((size_t)(3 * y + k / 3) * (size_t)(3 * w) + (size_t)(3 * x + k % 3)) * 4;
				memcpy(out + at, &o[k], 4);
			}
		}
}

/* Smallest factor 2^a 3^b (at most 64) that makes s a multiple of size; 0 if none. */
static int up_factor(int s, int size, int *twos, int *threes)
{
	int best = 0;
	for (int b = 0, p3 = 1; p3 <= 64; b++, p3 *= 3)
		for (int a = 0, k = p3; k <= 64; a++, k *= 2)
			if ((s * k) % size == 0 && (best == 0 || k < best)) {
				best = k;
				*twos = a;
				*threes = b;
			}
	return best;
}

/* Replaces *img (s x s) with its enlargement by 3 (three = 1) or by 2. */
static int enlarge(uint8_t **img, int *s, int three)
{
	int f = three ? 3 : 2;
	uint8_t *out = malloc((size_t)(*s * f) * (size_t)(*s * f) * 4);
	if (!out)
		return -1;
	if (three)
		icon_scale3x(*img, *s, *s, out);
	else
		m3g_scale2x(*img, *s, *s, out);
	free(*img);
	*img = out;
	*s *= f;
	return 0;
}

/* Averages r x r boxes of an s x s image into a (s / r) image, colors weighted by alpha. */
static void reduce(const uint8_t *src, int s, int r, uint8_t *out)
{
	int n = s / r;
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++) {
			unsigned long sum[4] = {0, 0, 0, 0};
			for (int v = 0; v < r * r; v++) {
				const uint8_t *p = src + ((size_t)(y * r + v / r) * (size_t)s + (size_t)(x * r + v % r)) * 4;
				for (int c = 0; c < 3; c++)
					sum[c] += (unsigned long)p[c] * p[3];
				sum[3] += p[3];
			}
			uint8_t *o = out + ((size_t)y * (size_t)n + (size_t)x) * 4;
			for (int c = 0; c < 3; c++)
				o[c] = (uint8_t)(sum[3] ? (sum[c] + sum[3] / 2) / sum[3] : 0);
			o[3] = (uint8_t)((sum[3] + (unsigned long)(r * r) / 2) / (unsigned long)(r * r));
		}
}

/* The image centered on a transparent s x s square, s = max(w, h). */
static uint8_t *square(const uint8_t *rgba, int w, int h, int *s)
{
	*s = w > h ? w : h;
	uint8_t *sq = calloc((size_t)*s * (size_t)*s, 4);
	if (!sq)
		return NULL;
	int ox = (*s - w) / 2, oy = (*s - h) / 2;
	for (int y = 0; y < h; y++)
		memcpy(sq + ((size_t)(y + oy) * (size_t)*s + (size_t)ox) * 4, rgba + (size_t)y * (size_t)w * 4, (size_t)w * 4);
	return sq;
}

static uint8_t *nearest(const uint8_t *src, int s, int size)
{
	uint8_t *out = malloc((size_t)size * (size_t)size * 4);
	if (out)
		for (int y = 0; y < size; y++)
			for (int x = 0; x < size; x++)
				memcpy(out + ((size_t)y * (size_t)size + (size_t)x) * 4,
					src + ((size_t)(y * s / size) * (size_t)s + (size_t)(x * s / size)) * 4, 4);
	return out;
}

uint8_t *icon_resize(const uint8_t *rgba, int w, int h, int size)
{
	int s, twos = 0, threes = 0;
	if (size <= 0 || w <= 0 || h <= 0)
		return NULL;
	uint8_t *img = square(rgba, w, h, &s), *out;
	if (!img)
		return NULL;
	if (!up_factor(s, size, &twos, &threes)) {
		out = nearest(img, s, size);
		free(img);
		return out;
	}
	for (int step = 0; step < threes + twos; step++)
		if (enlarge(&img, &s, step < threes) != 0) {
			free(img);
			return NULL;
		}
	out = malloc((size_t)size * (size_t)size * 4);
	if (out)
		reduce(img, s, s / size, out);
	free(img);
	return out;
}
