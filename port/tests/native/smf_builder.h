/*
 * smf_builder.h - builds small Standard MIDI Files in memory for the tests (nothing is read from a game).
 * Reliability: certain.
 */
#ifndef J2ME_TEST_SMF_BUILDER_H
#define J2ME_TEST_SMF_BUILDER_H

#include <stdint.h>
#include <string.h>

typedef struct {
	uint8_t data[4096];
	size_t len;
	size_t track_len_at;
} SmfBuilder;

static inline void sb_put(SmfBuilder *b, const void *p, size_t n)
{
	memcpy(b->data + b->len, p, n);
	b->len += n;
}

static inline void sb_u16(SmfBuilder *b, unsigned v)
{
	uint8_t x[2] = {(uint8_t)(v >> 8), (uint8_t)v};
	sb_put(b, x, 2);
}

static inline void sb_u32(SmfBuilder *b, unsigned v)
{
	uint8_t x[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
	sb_put(b, x, 4);
}

static inline void sb_vlq(SmfBuilder *b, unsigned v)
{
	uint8_t x[4];
	int n = 0;
	x[n++] = v & 0x7F;
	while (v >>= 7)
		x[n++] = (uint8_t)(0x80 | (v & 0x7F));
	while (n--)
		sb_put(b, &x[n], 1);
}

/* Header of a file with one track of the given division. */
static inline void sb_begin(SmfBuilder *b, unsigned format, unsigned ntracks, unsigned division)
{
	b->len = 0;
	sb_put(b, "MThd", 4);
	sb_u32(b, 6);
	sb_u16(b, format);
	sb_u16(b, ntracks);
	sb_u16(b, division);
}

static inline void sb_track(SmfBuilder *b)
{
	sb_put(b, "MTrk", 4);
	b->track_len_at = b->len;
	sb_u32(b, 0);
}

static inline void sb_end_track(SmfBuilder *b, unsigned delta)
{
	sb_vlq(b, delta);
	sb_put(b, "\xFF\x2F\x00", 3);
	size_t n = b->len - b->track_len_at - 4;
	uint8_t x[4] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
	memcpy(b->data + b->track_len_at, x, 4);
}

static inline void sb_event3(SmfBuilder *b, unsigned delta, unsigned status, unsigned d1, unsigned d2)
{
	uint8_t x[3] = {(uint8_t)status, (uint8_t)d1, (uint8_t)d2};
	sb_vlq(b, delta);
	sb_put(b, x, 3);
}

static inline void sb_tempo(SmfBuilder *b, unsigned delta, unsigned us_per_quarter)
{
	uint8_t x[6] = {0xFF, 0x51, 3, (uint8_t)(us_per_quarter >> 16), (uint8_t)(us_per_quarter >> 8), (uint8_t)us_per_quarter};
	sb_vlq(b, delta);
	sb_put(b, x, 6);
}

#endif
