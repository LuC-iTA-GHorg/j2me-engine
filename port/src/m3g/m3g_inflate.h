/*
 * m3g_inflate.h - minimal DEFLATE / zlib decompressor and Adler-32.
 *
 * Needed by the M3G loader (compression scheme 1 is zlib), the PNG reader and the JAR (zip) reader of the tools.
 */
#ifndef M3G_INFLATE_H
#define M3G_INFLATE_H

#include <stddef.h>
#include <stdint.h>

/* Inflates a raw DEFLATE stream into dst, which must hold exactly dst_len bytes.
 * Returns 0 on success, negative on malformed input or when the output does not fit/fill dst_len bytes. */
int m3g_inflate_raw(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

/* Same for a zlib stream (2-byte header, DEFLATE data, Adler-32 trailer which is verified). */
int m3g_zlib_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

uint32_t m3g_adler32(uint32_t adler, const uint8_t *data, size_t len);

/* Wraps data in a zlib stream of stored blocks (no compression). Returns a malloc'd buffer. */
uint8_t *m3g_zlib_store(const uint8_t *raw, size_t n, size_t *out_len);

#endif
