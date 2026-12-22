/*
 * m3g_inflate.h - zlib streams and Adler-32 on the DEFLATE decoder and encoder of the engine (src/jar).
 *
 * Needed by the M3G loader (compression scheme 1 is zlib) and the PNG reader and writer.
 */
#ifndef M3G_INFLATE_H
#define M3G_INFLATE_H

#include <stddef.h>
#include <stdint.h>

/* Inflates a zlib stream (2-byte header, DEFLATE data, Adler-32 trailer which is verified) into dst, which must hold
 * exactly dst_len bytes. Returns 0 on success, negative on malformed input or when the output does not fill dst. */
int m3g_zlib_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

uint32_t m3g_adler32(uint32_t adler, const uint8_t *data, size_t len);

/* Compresses data into a zlib stream. Returns a malloc'd buffer (*out_len bytes), or NULL if memory runs out. */
uint8_t *m3g_zlib_compress(const uint8_t *raw, size_t n, size_t *out_len);

#endif
