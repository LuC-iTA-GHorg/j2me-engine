/*
 * deflate.c - raw DEFLATE encoder (see deflate.h): LZ77 with hash chains over the 32 KB window, greedy matches, written
 * as one block with the fixed Huffman codes. No code tables have to be built or stored, and on the images it is
 * for (enlarged pixel art, screenshots: long repeats of the row above) the codes matter far less than the matches.
 * Source: RFC 1951, sections 3.2.5 (length and distance codes) and 3.2.6 (fixed codes). Reliability: certain (every
 * stream of the tests is read back by inflate.c and by the System.IO.Compression decoder of Windows).
 */
#include "deflate.h"

#include <stdlib.h>

enum { WINDOW = 32768, MIN_MATCH = 3, MAX_MATCH = 258, HASH_SIZE = 1 << 15, MAX_CHAIN = 128, NONE = -1 };

typedef struct {
	uint8_t *out;
	size_t len;
	uint32_t acc; /* bits not written yet, first bit lowest */
	int nbits;
} Bits;

/* The last position of every hash value, and for every position of the window the one before it with the same hash. */
typedef struct {
	int64_t head[HASH_SIZE], prev[WINDOW];
} Chains;

/* Appends n bits (at most 16), lowest first: the order of extra bits and block headers. */
static void put_bits(Bits *b, uint32_t v, int n)
{
	b->acc |= v << b->nbits;
	b->nbits += n;
	while (b->nbits >= 8) {
		b->out[b->len++] = (uint8_t)b->acc;
		b->acc >>= 8;
		b->nbits -= 8;
	}
}

/* Huffman codes go highest bit first. */
static void put_code(Bits *b, uint32_t code, int n)
{
	uint32_t r = 0;
	for (int i = 0; i < n; i++)
		r |= (code >> i & 1) << (n - 1 - i);
	put_bits(b, r, n);
}

/* Fixed code of a literal, the end of block (256) or a length symbol. */
static void put_symbol(Bits *b, uint32_t s)
{
	if (s < 144)
		put_code(b, 0x30 + s, 8);
	else if (s < 256)
		put_code(b, 0x190 + s - 144, 9);
	else if (s < 280)
		put_code(b, s - 256, 7);
	else
		put_code(b, 0xC0 + s - 280, 8);
}

static int log2_floor(uint32_t v)
{
	int n = 0;
	while (v >>= 1)
		n++;
	return n;
}

static void put_match(Bits *b, int length, uint32_t distance)
{
	uint32_t l = (uint32_t)length - MIN_MATCH, d = distance - 1;
	if (length == MAX_MATCH) {
		put_symbol(b, 285);
	} else if (l < 8) {
		put_symbol(b, 257 + l);
	} else {
		int extra = log2_floor(l) - 2;
		put_symbol(b, 261 + 4 * (uint32_t)extra + (l >> extra & 3));
		put_bits(b, l & ((1u << extra) - 1), extra);
	}
	if (d < 4) {
		put_code(b, d, 5);
	} else {
		int extra = log2_floor(d) - 1;
		put_code(b, 2 * (uint32_t)extra + 2 + (d >> extra & 1), 5);
		put_bits(b, d & ((1u << extra) - 1), extra);
	}
}

static uint32_t hash3(const uint8_t *p)
{
	return ((uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]) * 0x9E3779B1u >> 17;
}

static void remember(Chains *c, const uint8_t *src, size_t n, size_t at)
{
	if (n - at < MIN_MATCH)
		return;
	uint32_t h = hash3(src + at);
	c->prev[at % WINDOW] = c->head[h];
	c->head[h] = (int64_t)at;
}

/* Longest earlier copy of the bytes at `at`: its length (0 when shorter than MIN_MATCH) and distance. */
static int find_match(const Chains *c, const uint8_t *src, size_t n, size_t at, uint32_t *distance)
{
	int max = n - at < MAX_MATCH ? (int)(n - at) : MAX_MATCH, best = 0;
	if (max < MIN_MATCH)
		return 0;
	int64_t from = c->head[hash3(src + at)];
	for (int tries = MAX_CHAIN; from != NONE && (int64_t)at - from <= WINDOW && tries > 0 && best < max; tries--) {
		int k = 0;
		while (k < max && src[from + k] == src[at + (size_t)k])
			k++;
		if (k > best) {
			best = k;
			*distance = (uint32_t)((int64_t)at - from);
		}
		int64_t older = c->prev[from % WINDOW];
		from = older < from ? older : NONE; /* the slot of a position that left the window holds a newer one */
	}
	return best >= MIN_MATCH ? best : 0;
}

uint8_t *deflate_raw(const uint8_t *src, size_t n, size_t *out_len)
{
	Bits b = {.out = malloc(n + n / 8 + 16)}; /* at worst every byte is a literal of 9 bits */
	Chains *c = malloc(sizeof *c);
	if (!b.out || !c) {
		free(b.out);
		free(c);
		return NULL;
	}
	for (int i = 0; i < HASH_SIZE; i++)
		c->head[i] = NONE;
	put_bits(&b, 1, 1); /* last block */
	put_bits(&b, 1, 2); /* fixed Huffman codes */
	for (size_t at = 0; at < n;) {
		uint32_t distance = 0;
		int length = find_match(c, src, n, at, &distance);
		if (length)
			put_match(&b, length, distance);
		else
			put_symbol(&b, src[at]);
		for (size_t end = at + (length ? (size_t)length : 1); at < end; at++)
			remember(c, src, n, at);
	}
	put_symbol(&b, 256);
	put_bits(&b, 0, 7); /* the last bits out, up to a whole byte */
	free(c);
	*out_len = b.len;
	return b.out;
}
