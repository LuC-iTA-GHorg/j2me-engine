/*
 * m3g_inflate.c - zlib wrapper (RFC 1950) and Adler-32 around the DEFLATE decoder and encoder of the engine (src/jar).
 *
 * The decoder (inflate.c) is shared with the JAR reader of j2c and of the runtime, so the engine has a single one.
 * Status: certain (RFC 1950; checked on the zlib sections of the M3G file and the PNG files of the target game).
 */
#include "m3g_inflate.h"

#include <stdlib.h>
#include <string.h>

#include "deflate.h"
#include "inflate.h"

uint32_t m3g_adler32(uint32_t adler, const uint8_t *data, size_t len)
{
    uint32_t a = adler & 0xFFFFu, b = adler >> 16;
    size_t i;
    for (i = 0; i < len; i++) {
        a = (a + data[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    return (b << 16) | a;
}

int m3g_zlib_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len)
{
    uint32_t want;
    if (src_len < 6 || (src[0] & 0x0F) != 8 || ((src[0] << 8) | src[1]) % 31 != 0 || (src[1] & 0x20)) {
        return -1;
    }
    if (inflate_raw(src + 2, src_len - 6, dst, dst_len) != (long)dst_len) {
        return -1;
    }
    want = ((uint32_t)src[src_len - 4] << 24) | ((uint32_t)src[src_len - 3] << 16) |
           ((uint32_t)src[src_len - 2] << 8) | src[src_len - 1];
    return m3g_adler32(1, dst, dst_len) == want ? 0 : -1;
}

uint8_t *m3g_zlib_compress(const uint8_t *raw, size_t n, size_t *out_len)
{
    size_t len = 0;
    uint8_t *body = deflate_raw(raw, n, &len), *z = body ? (uint8_t *)malloc(len + 6) : NULL;
    uint32_t ad = m3g_adler32(1, raw, n);
    if (z) {
        z[0] = 0x78;
        z[1] = 0x01;
        memcpy(z + 2, body, len);
        z[len + 2] = (uint8_t)(ad >> 24);
        z[len + 3] = (uint8_t)(ad >> 16);
        z[len + 4] = (uint8_t)(ad >> 8);
        z[len + 5] = (uint8_t)ad;
        *out_len = len + 6;
    }
    free(body);
    return z;
}
