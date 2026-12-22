/*
 * sf2_builder.h - a small SoundFont 2 file in memory for the tests: SF2_SAMPLES samples of different waves, each with
 * its own instrument and preset (program = sample number, bank 0). Nothing is read from a real SoundFont.
 * Source: SoundFont Technical Specification 2.04, section 7 (records of the pdta chunks). Reliability: certain.
 */
#ifndef J2ME_TEST_SF2_BUILDER_H
#define J2ME_TEST_SF2_BUILDER_H

#include <stdint.h>
#include <string.h>

enum { SF2_SAMPLES = 4, SF2_FRAMES = 700, SF2_TAIL = 46, SF2_STEP = SF2_FRAMES + SF2_TAIL };

typedef struct {
	uint8_t data[16384];
	size_t len;
} Sf2Builder;

static inline void fb_put(Sf2Builder *b, const void *p, size_t n)
{
	memcpy(b->data + b->len, p, n);
	b->len += n;
}

static inline void fb_num(Sf2Builder *b, uint32_t v, int bytes)
{
	for (int i = 0; i < bytes; i++)
		b->data[b->len++] = (uint8_t)(v >> (8 * i));
}

/* Opens a chunk (with the type of a LIST or RIFF, if any); fb_close writes its size. */
static inline size_t fb_open(Sf2Builder *b, const char *id, const char *type)
{
	size_t at = b->len;
	fb_put(b, id, 4);
	fb_num(b, 0, 4);
	if (type)
		fb_put(b, type, 4);
	return at;
}

static inline void fb_close(Sf2Builder *b, size_t at)
{
	size_t end = b->len;
	b->len = at + 4;
	fb_num(b, (uint32_t)(end - at - 8), 4);
	b->len = end;
}

static inline void fb_name(Sf2Builder *b)
{
	static const char name[20] = "test";
	fb_put(b, name, 20);
}

/* Bags (one per preset or instrument, ngen generators each) and an empty modulator list. */
static inline void fb_bags(Sf2Builder *b, const char *bag, const char *mod, int ngen)
{
	size_t at = fb_open(b, bag, NULL);
	for (int i = 0; i <= SF2_SAMPLES; i++) {
		fb_num(b, (uint32_t)(i * ngen), 2);
		fb_num(b, 0, 2);
	}
	fb_close(b, at);
	at = fb_open(b, mod, NULL);
	b->len += 10;
	fb_close(b, at);
}

static inline void fb_presets(Sf2Builder *b)
{
	size_t at = fb_open(b, "phdr", NULL);
	for (int i = 0; i <= SF2_SAMPLES; i++) {
		fb_name(b);
		fb_num(b, (uint32_t)i, 2);
		fb_num(b, 0, 2);
		fb_num(b, (uint32_t)i, 2);
		b->len += 12;
	}
	fb_close(b, at);
	fb_bags(b, "pbag", "pmod", 1);
	at = fb_open(b, "pgen", NULL);
	for (int i = 0; i <= SF2_SAMPLES; i++) {
		fb_num(b, i < SF2_SAMPLES ? 41 : 0, 2); /* instrument */
		fb_num(b, i < SF2_SAMPLES ? (uint32_t)i : 0, 2);
	}
	fb_close(b, at);
}

static inline void fb_instruments(Sf2Builder *b)
{
	size_t at = fb_open(b, "inst", NULL);
	for (int i = 0; i <= SF2_SAMPLES; i++) {
		fb_name(b);
		fb_num(b, (uint32_t)i, 2);
	}
	fb_close(b, at);
	fb_bags(b, "ibag", "imod", 2);
	at = fb_open(b, "igen", NULL);
	for (int i = 0; i < SF2_SAMPLES; i++) {
		fb_num(b, 54, 2); /* sampleModes: loop */
		fb_num(b, 1, 2);
		fb_num(b, 53, 2); /* sampleID */
		fb_num(b, (uint32_t)i, 2);
	}
	fb_num(b, 0, 4);
	fb_close(b, at);
}

static inline void fb_headers(Sf2Builder *b)
{
	size_t at = fb_open(b, "shdr", NULL);
	for (uint32_t i = 0; i < SF2_SAMPLES; i++) {
		uint32_t start = i * SF2_STEP;
		fb_name(b);
		fb_num(b, start, 4);
		fb_num(b, start + SF2_FRAMES, 4);
		fb_num(b, start + 100, 4);
		fb_num(b, start + 600, 4);
		fb_num(b, 22050, 4);
		fb_num(b, 60, 2); /* pitch and correction */
		fb_num(b, 0, 2);
		fb_num(b, 1, 2); /* mono */
	}
	b->len += 46;
	fb_close(b, at);
}

static inline void fb_build(Sf2Builder *b)
{
	memset(b, 0, sizeof *b);
	size_t riff = fb_open(b, "RIFF", "sfbk"), at = fb_open(b, "LIST", "INFO");
	fb_close(b, at);
	at = fb_open(b, "LIST", "sdta");
	size_t smpl = fb_open(b, "smpl", NULL);
	for (int i = 0; i < SF2_SAMPLES * SF2_STEP; i++) {
		int k = i % SF2_STEP, period = 20 + 10 * (i / SF2_STEP);
		fb_num(b, k < SF2_FRAMES ? (uint32_t)(k % period * 20000 / period - 10000 + k) : 0, 2);
	}
	fb_close(b, smpl);
	fb_close(b, at);
	at = fb_open(b, "LIST", "pdta");
	fb_presets(b);
	fb_instruments(b);
	fb_headers(b);
	fb_close(b, at);
	fb_close(b, riff);
}

#endif
