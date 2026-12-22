/*
 * m3g_png.h - small PNG reader and writer (used for the HD texture files and by the m3gview tool).
 *
 * Reader: non-interlaced and Adam7 interlaced images of any color type and bit depth; output is always 8-bit RGBA.
 * Writer: 8-bit RGBA, no scanline filters, compressed by the DEFLATE encoder of the engine (src/jar/deflate.c).
 */
#ifndef M3G_PNG_H
#define M3G_PNG_H

#include <stddef.h>
#include <stdint.h>

/* Returns a malloc'd w*h*4 RGBA buffer, or NULL if the data is not a supported PNG. */
uint8_t *m3g_png_decode(const uint8_t *data, size_t len, int *w, int *h);
/* Reads a file and decodes it; NULL if the file is missing or unsupported. */
uint8_t *m3g_png_load_file(const char *path, int *w, int *h);
/* Encodes an RGBA image in memory (malloc'd, *len bytes); NULL if memory runs out. */
uint8_t *m3g_png_encode(const uint8_t *rgba, int w, int h, size_t *len);
/* Writes an RGBA image; returns 0 on success. */
int m3g_png_write(const char *path, const uint8_t *rgba, int w, int h);

#endif
