/*
 * ico_write.c - the .ico file: ICONDIR, one ICONDIRENTRY per image, then the images.
 * Source: Microsoft documentation of the ICO format (ICONDIR/ICONDIRENTRY, BITMAPINFOHEADER with double height,
 * bottom-up 32-bit BGRA pixels followed by the 1-bit AND mask, rows padded to 4 bytes; PNG images accepted from
 * Windows Vista, used for 256 x 256). Reliability: certain (read back by windres and shown by Explorer).
 */
#include "j2icon.h"
#include "m3g_png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void le16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void le32(uint8_t *p, uint32_t v) { le16(p, v & 0xFFFFu); le16(p + 2, v >> 16); }

/* BITMAPINFOHEADER, pixels and AND mask of one square image (malloc'd). */
static uint8_t *bmp_image(const uint8_t *rgba, int s, size_t *len)
{
	size_t mask_row = (size_t)((s + 31) / 32) * 4, pix = (size_t)s * (size_t)s * 4;
	uint8_t *b = calloc(40 + pix + mask_row * (size_t)s, 1);
	if (!b)
		return NULL;
	le32(b, 40);
	le32(b + 4, (uint32_t)s);
	le32(b + 8, (uint32_t)(2 * s));
	le16(b + 12, 1);
	le16(b + 14, 32);
	le32(b + 20, (uint32_t)(pix + mask_row * (size_t)s));
	for (int y = 0; y < s; y++)
		for (int x = 0; x < s; x++) {
			const uint8_t *p = rgba + ((size_t)y * (size_t)s + (size_t)x) * 4;
			size_t row = (size_t)(s - 1 - y);
			uint8_t *o = b + 40 + (row * (size_t)s + (size_t)x) * 4;
			o[0] = p[2];
			o[1] = p[1];
			o[2] = p[0];
			o[3] = p[3];
			if (p[3] == 0)
				b[40 + pix + row * mask_row + (size_t)x / 8] |= (uint8_t)(0x80 >> (x % 8));
		}
	*len = 40 + pix + mask_row * (size_t)s;
	return b;
}

int j2icon_write_ico(const char *path, uint8_t *const *imgs, const int *sizes, int n)
{
	uint8_t head[6] = {0, 0, 1, 0, 0, 0}, entry[16];
	uint8_t *data[16];
	size_t len[16];
	uint32_t offset = 6 + 16 * (uint32_t)n;
	int ok = n > 0 && n <= 16;
	for (int i = 0; ok && i < n; i++) {
		data[i] = sizes[i] > 128 ? m3g_png_encode(imgs[i], sizes[i], sizes[i], &len[i]) : bmp_image(imgs[i], sizes[i], &len[i]);
		ok = data[i] != NULL;
		if (!ok)
			n = i;
	}
	FILE *f = ok ? fopen(path, "wb") : NULL;
	if (f) {
		le16(head + 4, (unsigned)n);
		fwrite(head, 1, 6, f);
		for (int i = 0; i < n; i++) {
			memset(entry, 0, sizeof entry);
			entry[0] = entry[1] = (uint8_t)(sizes[i] >= 256 ? 0 : sizes[i]);
			le16(entry + 4, 1);
			le16(entry + 6, 32);
			le32(entry + 8, (uint32_t)len[i]);
			le32(entry + 12, offset);
			offset += (uint32_t)len[i];
			fwrite(entry, 1, 16, f);
		}
		for (int i = 0; i < n; i++)
			fwrite(data[i], 1, len[i], f);
		ok = fclose(f) == 0;
	} else
		ok = 0;
	for (int i = 0; i < n; i++)
		free(data[i]);
	return ok ? 0 : -1;
}
