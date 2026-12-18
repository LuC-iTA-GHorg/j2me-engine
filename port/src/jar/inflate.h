/*
 * inflate.h - raw DEFLATE decoder (RFC 1951), enough for the entries of a JAR (zip) file.
 * Source: RFC 1951. Reliability: certain (checked against the JAR entries and their CRC-32).
 */
#ifndef J2ME_INFLATE_H
#define J2ME_INFLATE_H

#include <stddef.h>
#include <stdint.h>

/* Decodes the raw deflate stream src[0..src_len) into dst[0..dst_len). Returns the number of bytes
 * written, or -1 on a malformed stream or when dst is too small. */
long inflate_raw(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

/* CRC-32 (zip polynomial) of data[0..len). */
uint32_t crc32_zip(const uint8_t *data, size_t len);

#endif
