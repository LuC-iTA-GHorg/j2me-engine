/*
 * deflate.h - raw DEFLATE encoder (RFC 1951): the counterpart of inflate.h, used by the PNG writer.
 */
#ifndef J2ME_DEFLATE_H
#define J2ME_DEFLATE_H

#include <stddef.h>
#include <stdint.h>

/* Compresses src[0..n) into one raw deflate stream (malloc'd, *out_len bytes); NULL if memory runs out. */
uint8_t *deflate_raw(const uint8_t *src, size_t n, size_t *out_len);

#endif
