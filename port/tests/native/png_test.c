/*
 * png_test.c - tests of the PNG reader of the M3G module (m3g_png.c) with images built here (no game data): the
 * same pixels written as a plain PNG (by m3g_png_encode) and as an Adam7 interlaced PNG (written below, with the
 * Up filter on odd rows of each pass, so the first row of a pass must not look at the pass before) decode to the
 * same RGBA; so do sizes smaller than the 8x8 Adam7 grid, where some passes are empty. A palette image with
 * 2-bit indices and tRNS checks the expansion of packed samples in the passes. The compressor of the writer is tested
 * on its own with noise, copies at every distance and constant data.
 * Source: PNG specification (ISO/IEC 15948), section 8.2 (Adam7) and 9 (filters).
 */
#include "check.h"
#include "m3g_inflate.h"
#include "m3g_png.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
	uint8_t *d;
	size_t n;
} Buf;

static void put(Buf *b, const void *p, size_t n)
{
	b->d = realloc(b->d, b->n + n);
	memcpy(b->d + b->n, p, n);
	b->n += n;
}

static void put32(Buf *b, uint32_t v)
{
	uint8_t q[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
	put(b, q, 4);
}

/* A chunk; the reader does not check CRCs, so they are left 0. */
static void chunk(Buf *png, const char *type, const uint8_t *body, size_t n)
{
	put32(png, (uint32_t)n);
	put(png, type, 4);
	if (n) put(png, body, n);
	put32(png, 0);
}

/* zlib stream of stored blocks. */
static void zstored(Buf *z, const uint8_t *raw, size_t n)
{
	static const uint8_t head[2] = {0x78, 0x01};
	size_t at = 0;
	put(z, head, 2);
	do {
		size_t k = n - at > 65535 ? 65535 : n - at;
		uint8_t h[5] = {(uint8_t)(at + k == n), (uint8_t)k, (uint8_t)(k >> 8), (uint8_t)~k, (uint8_t)(~k >> 8)};
		put(z, h, 5);
		put(z, raw + at, k);
		at += k;
	} while (at < n);
	put32(z, m3g_adler32(1, raw, n));
}

/* Adam7 PNG of samples[] (w*h samples of spp bytes, or packed `depth`-bit indices when depth < 8). */
static Buf adam7(const uint8_t *samples, int w, int h, int ctype, int depth, int spp, const uint8_t *plte, int npal)
{
	static const int X0[7] = {0, 4, 0, 2, 0, 1, 0}, Y0[7] = {0, 0, 4, 0, 2, 0, 1};
	static const int DX[7] = {8, 8, 4, 4, 2, 2, 1}, DY[7] = {8, 8, 8, 4, 4, 2, 2};
	static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
	Buf raw = {0}, z = {0}, png = {0};
	uint8_t ihdr[13] = {0};
	for (int p = 0; p < 7; p++) {
		int pw = w > X0[p] ? (w - X0[p] + DX[p] - 1) / DX[p] : 0, ph = h > Y0[p] ? (h - Y0[p] + DY[p] - 1) / DY[p] : 0;
		size_t stride = ((size_t)pw * (size_t)spp * (size_t)depth + 7) / 8;
		uint8_t prev[256] = {0}, cur[256];
		if (!pw || !ph) continue;
		for (int y = 0; y < ph; y++) {
			uint8_t f = (uint8_t)(y % 2 ? 2 : 0), row[256];
			memset(cur, 0, sizeof cur);
			for (int x = 0; x < pw; x++) {
				int sx = X0[p] + x * DX[p], sy = Y0[p] + y * DY[p];
				if (depth < 8) {
					int v = samples[sy * w + sx];
					cur[(x * depth) / 8] |= (uint8_t)(v << (8 - depth - (x * depth) % 8));
				} else {
					memcpy(cur + (size_t)x * (size_t)spp, samples + ((size_t)sy * (size_t)w + (size_t)sx) * (size_t)spp, (size_t)spp);
				}
			}
			for (size_t i = 0; i < stride; i++) row[i] = (uint8_t)(f == 2 ? cur[i] - prev[i] : cur[i]);
			put(&raw, &f, 1);
			put(&raw, row, stride);
			memcpy(prev, cur, sizeof prev);
		}
	}
	zstored(&z, raw.d, raw.n);
	put(&png, sig, 8);
	ihdr[0] = 0, ihdr[3] = (uint8_t)w, ihdr[7] = (uint8_t)h;
	ihdr[8] = (uint8_t)depth, ihdr[9] = (uint8_t)ctype, ihdr[12] = 1;
	chunk(&png, "IHDR", ihdr, 13);
	if (plte) {
		uint8_t trns[2] = {255, 0};
		chunk(&png, "PLTE", plte, (size_t)npal * 3);
		chunk(&png, "tRNS", trns, 2); /* index 1 transparent */
	}
	chunk(&png, "IDAT", z.d, z.n);
	chunk(&png, "IEND", NULL, 0);
	free(raw.d);
	free(z.d);
	return png;
}

/* An RGBA image of w x h with a pattern that differs in every pixel and channel. */
static uint8_t *pattern(int w, int h)
{
	uint8_t *p = malloc((size_t)w * (size_t)h * 4);
	for (int i = 0; i < w * h * 4; i++) p[i] = (uint8_t)(i * 37 + i / 7);
	return p;
}

static void rgba_case(int w, int h)
{
	uint8_t *px = pattern(w, h), *a, *b;
	size_t n;
	int aw, ah, bw, bh;
	uint8_t *plain = m3g_png_encode(px, w, h, &n);
	Buf interlaced = adam7(px, w, h, 6, 8, 4, NULL, 0);
	a = m3g_png_decode(plain, n, &aw, &ah);
	b = m3g_png_decode(interlaced.d, interlaced.n, &bw, &bh);
	CHECK(a && b && aw == w && ah == h && bw == w && bh == h);
	CHECK(a && b && !memcmp(a, px, (size_t)w * (size_t)h * 4) && !memcmp(b, px, (size_t)w * (size_t)h * 4));
	free(px), free(a), free(b), free(plain), free(interlaced.d);
}

static void palette_case(void)
{
	static const uint8_t plte[12] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 200, 210, 220};
	enum { W = 11, H = 9 };
	uint8_t idx[W * H];
	int w, h, ok = 1;
	for (int i = 0; i < W * H; i++) idx[i] = (uint8_t)((i * 5 + i / W) % 4);
	Buf interlaced = adam7(idx, W, H, 3, 2, 1, plte, 4);
	uint8_t *out = m3g_png_decode(interlaced.d, interlaced.n, &w, &h);
	CHECK(out && w == W && h == H);
	for (int i = 0; out && i < W * H; i++) {
		const uint8_t *e = plte + idx[i] * 3;
		ok &= out[i * 4] == e[0] && out[i * 4 + 1] == e[1] && out[i * 4 + 2] == e[2] && out[i * 4 + 3] == (idx[i] == 1 ? 0 : 255);
	}
	CHECK(out && ok);
	free(out), free(interlaced.d);
}

/* What m3g_zlib_compress writes is read back by the decoder, for sizes from nothing to several windows. */
static void round_trip(const uint8_t *src, size_t n, size_t at_most)
{
	size_t len = 0;
	uint8_t *z = m3g_zlib_compress(src, n, &len), *back = malloc(n + 1);
	CHECK(z && len <= at_most && m3g_zlib_decompress(z, len, back, n) == 0 && !memcmp(src, back, n));
	free(z), free(back);
}

static void compress_case(void)
{
	enum { N = 200000 };
	uint8_t *src = malloc(N);
	uint32_t seed = 1;
	size_t i = 0;
	while (i < N) { /* noise, and now and then a copy of 3 to 300 bytes from up to 40000 bytes before */
		seed = seed * 1103515245u + 12345u;
		size_t len = seed >> 28 == 0 ? 3 + (seed >> 8) % 298 : 1, back = 1 + (seed >> 4) % 40000;
		for (size_t k = 0; k < len && i < N; k++, i++)
			src[i] = len > 1 && back <= i ? src[i - back] : (uint8_t)(seed >> 16);
	}
	for (size_t n = 0; n < 300; n++)
		round_trip(src, n, n + n / 8 + 16);
	round_trip(src, 32768, 32768);
	round_trip(src, N, N / 2);
	memset(src, 7, N);
	round_trip(src, N, N / 100);
	free(src);
}

int main(void)
{
	rgba_case(13, 11);
	rgba_case(1, 1);
	rgba_case(3, 2);
	rgba_case(8, 8);
	palette_case();
	compress_case();
	return checks_report("png_test");
}
