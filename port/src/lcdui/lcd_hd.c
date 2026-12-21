/*
 * lcd_hd.c - pixels of an application image at the scale of the drawing target, with HD replacements.
 *
 * Games often keep their PNG files inside their own data files and hand the bytes to Image.createImage, so the
 * runtime identifies an image by its *resource index*: the position of the PNG among the PNG streams embedded in
 * a data file of the JAR (signature, chunks up to IEND, in file order). The first data file that contains PNGs
 * gives the names "NN" (two digits at least: 07); the next ones "<file>_NN"; a stand-alone PNG entry gives its
 * path with '/' turned into '_'. With --hd <folder>, the file "<name>_scale2x.png" or "<name>.png" is used if it
 * is exactly twice the size of the original; otherwise the image is enlarged with Scale2x (--scale2x 1) or by
 * copying pixels. At scale 4 Scale2x is applied once more to the HD file, or twice to the original (Scale4x).
 * Source: PNG specification (signature, chunk layout); Scale2x (AdvMAME2x), shared with the M3G
 * module. Reliability: certain.
 */
#include "lcdui.h"
#include "m3g.h"
#include "m3g_png.h"
#include "../jar/inflate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t crc, len; char name[64]; } PngId;

static PngId *ids;
static int nids, ids_ready;
static const uint8_t png_sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* Length of the PNG stream at p (signature to the end of IEND), or 0 if it is not a complete PNG. */
static size_t png_length(const uint8_t *p, size_t avail)
{
	size_t at = 8;
	if (avail < 8 || memcmp(p, png_sig, 8) != 0)
		return 0;
	while (at + 12 <= avail) {
		uint32_t n = be32(p + at);
		if (n > avail - at - 12)
			return 0;
		int end = memcmp(p + at + 4, "IEND", 4) == 0;
		at += 12 + (size_t)n;
		if (end)
			return at;
	}
	return 0;
}

static void add_id(const uint8_t *p, size_t len, const char *name)
{
	PngId *bigger = realloc(ids, (size_t)(nids + 1) * sizeof *ids);
	if (!bigger)
		return;
	ids = bigger;
	ids[nids].crc = crc32_zip(p, len);
	ids[nids].len = (uint32_t)len;
	snprintf(ids[nids].name, sizeof ids[nids].name, "%s", name);
	nids++;
}

/* Records the PNG streams embedded in one data file; returns how many. */
static int scan_container(const char *entry, const uint8_t *d, size_t size, int containers)
{
	int count = 0;
	char name[64];
	for (size_t at = 0; at + 8 <= size; at++) {
		size_t len = at[d] == 0x89 ? png_length(d + at, size - at) : 0;
		if (!len)
			continue;
		if (containers == 0)
			snprintf(name, sizeof name, "%02d", count);
		else
			snprintf(name, sizeof name, "%.40s_%02d", entry, count);
		add_id(d + at, len, name);
		count++;
		at += len - 1;
	}
	return count;
}

static void build_ids(void)
{
	int containers = 0;
	ids_ready = 1;
	for (int i = 0; i < rt_resource_count(); i++) {
		const char *n = rt_resource_name(i);
		size_t nl = strlen(n), size = 0;
		if (nl == 0 || n[nl - 1] == '/' || (nl > 6 && strcmp(n + nl - 6, ".class") == 0) || strncmp(n, "META-INF/", 9) == 0)
			continue;
		uint8_t *d = rt_resource_bytes(n, &size);
		if (!d)
			continue;
		if (nl > 4 && strcmp(n + nl - 4, ".png") == 0 && png_length(d, size) == size) {
			char flat[64];
			snprintf(flat, sizeof flat, "%.59s", n);
			for (char *c = flat; *c; c++)
				*c = *c == '/' ? '_' : *c;
			flat[strlen(flat) - 4] = 0;
			add_id(d, size, flat);
		} else if (scan_container(n, d, size, containers) > 0) {
			containers++;
		}
		free(d);
	}
}

static const char *find_name(const uint8_t *png, size_t len)
{
	uint32_t crc = crc32_zip(png, len);
	if (!ids_ready)
		build_ids();
	for (int i = 0; i < nids; i++)
		if (ids[i].len == len && ids[i].crc == crc)
			return ids[i].name;
	return NULL;
}

/* Loads <dir>/<name><suffix>.png if it is exactly 2w x 2h. */
static uint8_t *load_hd(const char *name, const char *suffix, int w, int h)
{
	char path[1200];
	int fw = 0, fh = 0;
	snprintf(path, sizeof path, "%s/%s%s.png", lcd_cfg.hd_dir, name, suffix);
	uint8_t *px = m3g_png_load_file(path, &fw, &fh);
	if (px && (fw != 2 * w || fh != 2 * h)) {
		fprintf(stderr, "lcdui: %s is %dx%d, not twice %dx%d: ignored\n", path, fw, fh, w, h);
		free(px);
		return NULL;
	}
	return px;
}

/* Copies RGBA bytes into the surface as 0xAARRGGBB, enlarging by `rep` (1, 2 or 4) through pixel copies. */
static void store(LcdSurface *out, const uint8_t *rgba, int pw, int ph, int rep)
{
	int ow = pw * rep;
	for (int y = 0; y < ph * rep; y++)
		for (int x = 0; x < ow; x++) {
			const uint8_t *p = rgba + ((size_t)(y / rep) * (size_t)pw + (size_t)(x / rep)) * 4;
			out->px[(size_t)y * (size_t)ow + (size_t)x] = (uint32_t)p[3] << 24 | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
		}
}

/* Pixels at k (2 or 4) times the original, or NULL: the HD file (2x), else the original, then Scale2x up to k
 * (Scale4x at 4); with --scale2x 0 only the HD file, and *f tells its factor (1: none, 2: the file). */
static uint8_t *hd_pixels(const uint8_t *png, size_t len, const uint8_t *rgba, int w, int h, int k, int *f)
{
	const char *name = lcd_cfg.hd_dir ? find_name(png, len) : NULL;
	uint8_t *px = NULL, *out;
	if (name && !(px = load_hd(name, "_scale2x", w, h)))
		px = load_hd(name, "", w, h);
	*f = px ? 2 : 1;
	if (!lcd_cfg.scale2x)
		return px;
	out = px ? m3g_scale_times(px, 2 * w, 2 * h, k / 2) : m3g_scale_times(rgba, w, h, k);
	free(px);
	*f = out ? k : 1;
	return out;
}

int lcd_hd_image(const uint8_t *png, size_t len, LcdSurface *out)
{
	int w = 0, h = 0;
	uint8_t *rgba = m3g_png_decode(png, len, &w, &h);
	if (!rgba)
		return -1;
	if (lcd_surface_alloc(out, w, h, lcd_cfg.scale, 0) != 0) {
		free(rgba);
		return -1;
	}
	int k = lcd_cfg.scale, f = 1;
	uint8_t *hd = k >= 2 ? hd_pixels(png, len, rgba, w, h, k, &f) : NULL;
	if (hd)
		store(out, hd, f * w, f * h, k / f);
	else
		store(out, rgba, w, h, k);
	free(hd);
	free(rgba);
	return 0;
}
