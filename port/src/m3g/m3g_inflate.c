/*
 * m3g_inflate.c - DEFLATE decoder (RFC 1951), zlib wrapper (RFC 1950) and Adler-32.
 *
 * Canonical Huffman codes are decoded bit by bit with per-length counts. It is small and not fast, which is fine
 * for the few hundred kilobytes of a game's resources.
 * Status: certain (checked against the PNG files and JAR entries of the target game).
 */
#include "m3g_inflate.h"

#include <stdlib.h>
#include <string.h>

#define MAX_BITS 15

typedef struct {
    const uint8_t *src;
    size_t len, pos;
    uint32_t bitbuf;
    int bitcnt;
    uint8_t *dst;
    size_t dst_len, out;
} Inflater;

typedef struct {
    uint16_t count[MAX_BITS + 1];
    uint16_t symbol[288];
} Huffman;

static int get_bits(Inflater *s, int need)
{
    uint32_t val = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->pos >= s->len) {
            return -1;
        }
        val |= (uint32_t)s->src[s->pos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = val >> need;
    s->bitcnt -= need;
    return (int)(val & ((1u << need) - 1u));
}

static int decode(Inflater *s, const Huffman *h)
{
    int code = 0, first = 0, index = 0, len;
    for (len = 1; len <= MAX_BITS; len++) {
        int bit = get_bits(s, 1), count;
        if (bit < 0) {
            return -1;
        }
        code |= bit;
        count = h->count[len];
        if (code - count < first) {
            return h->symbol[index + (code - first)];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static int build(Huffman *h, const uint8_t *length, int n)
{
    int len, sym, left = 1;
    uint16_t offs[MAX_BITS + 1];
    memset(h->count, 0, sizeof h->count);
    for (sym = 0; sym < n; sym++) {
        h->count[length[sym]]++;
    }
    if (h->count[0] == n) {
        return 0;
    }
    for (len = 1; len <= MAX_BITS; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) {
            return -1;
        }
    }
    offs[1] = 0;
    for (len = 1; len < MAX_BITS; len++) {
        offs[len + 1] = (uint16_t)(offs[len] + h->count[len]);
    }
    for (sym = 0; sym < n; sym++) {
        if (length[sym] != 0) {
            h->symbol[offs[length[sym]]++] = (uint16_t)sym;
        }
    }
    return left;
}

static const uint16_t kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                      35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint16_t kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513,
                                       769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint16_t kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

static int codes(Inflater *s, const Huffman *lit, const Huffman *dist)
{
    for (;;) {
        int sym = decode(s, lit);
        if (sym < 0) {
            return -1;
        }
        if (sym < 256) {
            if (s->out >= s->dst_len) {
                return -1;
            }
            s->dst[s->out++] = (uint8_t)sym;
        } else if (sym == 256) {
            return 0;
        } else {
            int extra, len, d;
            size_t distance;
            sym -= 257;
            if (sym >= 29) {
                return -1;
            }
            extra = get_bits(s, kLenExtra[sym]);
            d = decode(s, dist);
            if (extra < 0 || d < 0 || d >= 30) {
                return -1;
            }
            len = kLenBase[sym] + extra;
            extra = get_bits(s, kDistExtra[d]);
            if (extra < 0) {
                return -1;
            }
            distance = (size_t)kDistBase[d] + (size_t)extra;
            if (distance > s->out || s->out + (size_t)len > s->dst_len) {
                return -1;
            }
            while (len-- > 0) {
                s->dst[s->out] = s->dst[s->out - distance];
                s->out++;
            }
        }
    }
}

static int stored_block(Inflater *s)
{
    unsigned len, nlen;
    s->bitbuf = 0;
    s->bitcnt = 0;
    if (s->pos + 4 > s->len) {
        return -1;
    }
    len = s->src[s->pos] | (unsigned)(s->src[s->pos + 1] << 8);
    nlen = s->src[s->pos + 2] | (unsigned)(s->src[s->pos + 3] << 8);
    s->pos += 4;
    if (len != (~nlen & 0xFFFFu) || s->pos + len > s->len || s->out + len > s->dst_len) {
        return -1;
    }
    memcpy(s->dst + s->out, s->src + s->pos, len);
    s->pos += len;
    s->out += len;
    return 0;
}

static int fixed_block(Inflater *s)
{
    Huffman lit, dist;
    uint8_t l[288];
    int i;
    for (i = 0; i < 144; i++) l[i] = 8;
    for (; i < 256; i++) l[i] = 9;
    for (; i < 280; i++) l[i] = 7;
    for (; i < 288; i++) l[i] = 8;
    build(&lit, l, 288);
    for (i = 0; i < 30; i++) l[i] = 5;
    build(&dist, l, 30);
    return codes(s, &lit, &dist);
}

static int read_lengths(Inflater *s, const Huffman *lencode, uint8_t *lengths, int total)
{
    int index = 0;
    while (index < total) {
        int sym = decode(s, lencode), prev = 0, rep, bits;
        if (sym < 0) {
            return -1;
        }
        if (sym < 16) {
            lengths[index++] = (uint8_t)sym;
            continue;
        }
        if (sym == 16) {
            if (index == 0) {
                return -1;
            }
            prev = lengths[index - 1];
        }
        bits = (sym == 16) ? 2 : (sym == 17 ? 3 : 7);
        rep = get_bits(s, bits);
        if (rep < 0) {
            return -1;
        }
        rep += (sym == 18) ? 11 : 3;
        if (index + rep > total) {
            return -1;
        }
        while (rep-- > 0) {
            lengths[index++] = (uint8_t)prev;
        }
    }
    return 0;
}

static int dynamic_block(Inflater *s)
{
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t lengths[320];
    Huffman lencode, lit, dist;
    int nlen = get_bits(s, 5), ndist = get_bits(s, 5), ncode = get_bits(s, 4), i;
    if (nlen < 0 || ndist < 0 || ncode < 0) {
        return -1;
    }
    nlen += 257;
    ndist += 1;
    ncode += 4;
    if (nlen > 286 || ndist > 30) {
        return -1;
    }
    memset(lengths, 0, sizeof lengths);
    for (i = 0; i < ncode; i++) {
        int v = get_bits(s, 3);
        if (v < 0) {
            return -1;
        }
        lengths[order[i]] = (uint8_t)v;
    }
    if (build(&lencode, lengths, 19) != 0) {
        return -1;
    }
    if (read_lengths(s, &lencode, lengths, nlen + ndist) != 0) {
        return -1;
    }
    if (build(&lit, lengths, nlen) < 0 || build(&dist, lengths + nlen, ndist) < 0) {
        return -1;
    }
    return codes(s, &lit, &dist);
}

int m3g_inflate_raw(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len)
{
    Inflater s;
    int last, type, err;
    memset(&s, 0, sizeof s);
    s.src = src;
    s.len = src_len;
    s.dst = dst;
    s.dst_len = dst_len;
    do {
        last = get_bits(&s, 1);
        type = get_bits(&s, 2);
        if (last < 0 || type < 0) {
            return -1;
        }
        err = (type == 0) ? stored_block(&s) : (type == 1) ? fixed_block(&s) : (type == 2) ? dynamic_block(&s) : -1;
        if (err != 0) {
            return -1;
        }
    } while (!last);
    return s.out == dst_len ? 0 : -1;
}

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
    if (m3g_inflate_raw(src + 2, src_len - 6, dst, dst_len) != 0) {
        return -1;
    }
    want = ((uint32_t)src[src_len - 4] << 24) | ((uint32_t)src[src_len - 3] << 16) |
           ((uint32_t)src[src_len - 2] << 8) | src[src_len - 1];
    return m3g_adler32(1, dst, dst_len) == want ? 0 : -1;
}

/* zlib stream made of stored (uncompressed) blocks; used by the PNG writer and by the loader's self test. */
uint8_t *m3g_zlib_store(const uint8_t *raw, size_t n, size_t *out_len)
{
    size_t blocks = n / 65535 + 1, i, pos = 2;
    uint8_t *z = (uint8_t *)malloc(n + blocks * 5 + 6);
    uint32_t ad = m3g_adler32(1, raw, n);
    if (!z) {
        return NULL;
    }
    z[0] = 0x78;
    z[1] = 0x01;
    for (i = 0; i < blocks; i++) {
        size_t chunk = n - i * 65535 > 65535 ? 65535 : n - i * 65535;
        z[pos++] = (uint8_t)(i == blocks - 1);
        z[pos++] = (uint8_t)chunk;
        z[pos++] = (uint8_t)(chunk >> 8);
        z[pos++] = (uint8_t)~chunk;
        z[pos++] = (uint8_t)(~chunk >> 8);
        memcpy(z + pos, raw + i * 65535, chunk);
        pos += chunk;
    }
    z[pos++] = (uint8_t)(ad >> 24);
    z[pos++] = (uint8_t)(ad >> 16);
    z[pos++] = (uint8_t)(ad >> 8);
    z[pos++] = (uint8_t)ad;
    *out_len = pos;
    return z;
}
