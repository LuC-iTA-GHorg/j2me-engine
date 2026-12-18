/*
 * inflate.c - raw DEFLATE decoder (RFC 1951): stored, fixed and dynamic Huffman blocks.
 * Source: RFC 1951 (canonical Huffman codes, length/distance tables). Reliability: certain.
 * Decoding uses counts and symbols per code length (canonical decoding, one bit at a time):
 * slow compared with table-driven decoders but tiny, and a JAR is decoded once.
 */
#include "inflate.h"

#include <string.h>

typedef struct {
	const uint8_t *src;
	size_t src_len, pos;
	uint32_t bitbuf;
	int bitcnt;
	uint8_t *dst;
	size_t dst_len, out;
	int error;
} Inflater;

typedef struct {
	uint16_t count[16];  /* number of codes of each length */
	uint16_t symbol[320]; /* symbols ordered by code */
} Huffman;

static const uint16_t len_base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t len_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t dist_base[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073,
	4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t dist_extra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
static const uint8_t clen_order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

static int get_bits(Inflater *s, int n)
{
	while (s->bitcnt < n) {
		if (s->pos >= s->src_len) {
			s->error = 1;
			return 0;
		}
		s->bitbuf |= (uint32_t)s->src[s->pos++] << s->bitcnt;
		s->bitcnt += 8;
	}
	int v = (int)(s->bitbuf & ((1u << n) - 1u));
	s->bitbuf >>= n;
	s->bitcnt -= n;
	return v;
}

/* Builds a canonical code from the code lengths; returns 0 when the lengths are valid. */
static int build_huffman(Huffman *h, const uint8_t *lengths, int n)
{
	uint16_t offs[16];
	memset(h->count, 0, sizeof(h->count));
	for (int i = 0; i < n; i++)
		h->count[lengths[i]]++;
	h->count[0] = 0;
	offs[1] = 0;
	for (int i = 1; i < 15; i++)
		offs[i + 1] = (uint16_t)(offs[i] + h->count[i]);
	for (int i = 0; i < n; i++)
		if (lengths[i])
			h->symbol[offs[lengths[i]]++] = (uint16_t)i;
	return 0;
}

static int decode_symbol(Inflater *s, const Huffman *h)
{
	int code = 0, first = 0, index = 0;
	for (int len = 1; len < 16; len++) {
		code |= get_bits(s, 1);
		int count = h->count[len];
		if (code - count < first)
			return h->symbol[index + (code - first)];
		index += count;
		first = (first + count) << 1;
		code <<= 1;
	}
	s->error = 1;
	return 0;
}

static void put_byte(Inflater *s, uint8_t b)
{
	if (s->out >= s->dst_len) {
		s->error = 1;
		return;
	}
	s->dst[s->out++] = b;
}

static void inflate_codes(Inflater *s, const Huffman *lit, const Huffman *dist)
{
	while (!s->error) {
		int sym = decode_symbol(s, lit);
		if (sym < 256) {
			put_byte(s, (uint8_t)sym);
			continue;
		}
		if (sym == 256)
			return;
		sym -= 257;
		if (sym >= 29) {
			s->error = 1;
			return;
		}
		int len = len_base[sym] + get_bits(s, len_extra[sym]);
		int dsym = decode_symbol(s, dist);
		if (dsym >= 30) {
			s->error = 1;
			return;
		}
		size_t d = (size_t)dist_base[dsym] + (size_t)get_bits(s, dist_extra[dsym]);
		if (d > s->out) {
			s->error = 1;
			return;
		}
		while (len-- > 0 && !s->error)
			put_byte(s, s->dst[s->out - d]);
	}
}

static void inflate_stored(Inflater *s)
{
	s->bitbuf = 0;
	s->bitcnt = 0;
	if (s->pos + 4 > s->src_len) {
		s->error = 1;
		return;
	}
	unsigned len = s->src[s->pos] | (unsigned)s->src[s->pos + 1] << 8;
	s->pos += 4;
	if (s->pos + len > s->src_len || s->out + len > s->dst_len) {
		s->error = 1;
		return;
	}
	memcpy(s->dst + s->out, s->src + s->pos, len);
	s->pos += len;
	s->out += len;
}

static void inflate_fixed(Inflater *s)
{
	uint8_t lengths[288];
	Huffman lit, dist;
	int i = 0;
	for (; i < 144; i++)
		lengths[i] = 8;
	for (; i < 256; i++)
		lengths[i] = 9;
	for (; i < 280; i++)
		lengths[i] = 7;
	for (; i < 288; i++)
		lengths[i] = 8;
	build_huffman(&lit, lengths, 288);
	for (i = 0; i < 30; i++)
		lengths[i] = 5;
	build_huffman(&dist, lengths, 30);
	inflate_codes(s, &lit, &dist);
}

static void inflate_dynamic(Inflater *s)
{
	uint8_t lengths[320] = {0};
	Huffman lit, dist, clen;
	int nlen = get_bits(s, 5) + 257, ndist = get_bits(s, 5) + 1, ncode = get_bits(s, 4) + 4;
	for (int i = 0; i < ncode; i++)
		lengths[clen_order[i]] = (uint8_t)get_bits(s, 3);
	build_huffman(&clen, lengths, 19);
	memset(lengths, 0, sizeof(lengths));
	for (int i = 0; i < nlen + ndist && !s->error;) {
		int sym = decode_symbol(s, &clen), rep = 0, val = 0;
		if (sym < 16) {
			lengths[i++] = (uint8_t)sym;
			continue;
		}
		if (sym == 16) {
			if (i == 0) {
				s->error = 1;
				return;
			}
			val = lengths[i - 1];
			rep = 3 + get_bits(s, 2);
		} else {
			rep = sym == 17 ? 3 + get_bits(s, 3) : 11 + get_bits(s, 7);
		}
		if (i + rep > nlen + ndist) {
			s->error = 1;
			return;
		}
		while (rep-- > 0)
			lengths[i++] = (uint8_t)val;
	}
	build_huffman(&lit, lengths, nlen);
	build_huffman(&dist, lengths + nlen, ndist);
	inflate_codes(s, &lit, &dist);
}

long inflate_raw(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len)
{
	Inflater s;
	memset(&s, 0, sizeof(s));
	s.src = src;
	s.src_len = src_len;
	s.dst = dst;
	s.dst_len = dst_len;
	int last;
	do {
		last = get_bits(&s, 1);
		int type = get_bits(&s, 2);
		if (type == 0)
			inflate_stored(&s);
		else if (type == 1)
			inflate_fixed(&s);
		else if (type == 2)
			inflate_dynamic(&s);
		else
			s.error = 1;
	} while (!last && !s.error);
	return s.error ? -1 : (long)s.out;
}

uint32_t crc32_zip(const uint8_t *data, size_t len)
{
	uint32_t crc = 0xFFFFFFFFu;
	for (size_t i = 0; i < len; i++) {
		crc ^= data[i];
		for (int k = 0; k < 8; k++)
			crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
	}
	return ~crc;
}
