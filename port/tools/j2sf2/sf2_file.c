/*
 * sf2_file.c - reads the layout of a SoundFont 2 file and writes it again with only the samples in use (see j2sf2.h).
 * Presets, instruments and every number stay as they are: only the sample data shrink, and the headers of the
 * samples follow them. Unused headers keep their place (instruments refer to them by index) with no data.
 * Source: SoundFont Technical Specification 2.04, sections 4 to 7 (RIFF chunks; shdr record of 46 bytes: name 20, start,
 * end, startloop, endloop, rate, pitch, correction, link 2, type 2; 46 zero frames after a sample).
 * Reliability: certain (the reduced files are loaded and compared by the tests).
 */
#include "j2sf2.h"

#include <stdlib.h>
#include <string.h>

enum { SHDR_SIZE = 46, START = 20, END = 24, LOOP_START = 28, LOOP_END = 32, TYPE = 44, TAIL = 46, COMPRESSED = 0x30 };

static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void put_le32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

/* Finds the chunk `id` among those of data[at..end): offset of its header, or 0. */
static size_t find_chunk(const uint8_t *data, size_t at, size_t end, const char *id, const char *list)
{
	while (at < end && end - at >= 8) {
		size_t len = le32(data + at + 4);
		if (len > end - at - 8)
			return 0;
		if (!memcmp(data + at, id, 4) && (!list || (len >= 4 && !memcmp(data + at + 8, list, 4))))
			return at;
		at += 8 + len + (len & 1);
	}
	return 0;
}

static size_t chunk_end(const uint8_t *data, size_t at) { return at + 8 + le32(data + at + 4); }

/* The sample data and loop of a header lie inside the smpl chunk, uncompressed. */
static int header_ok(const Sf2 *sf, const uint8_t *h)
{
	uint32_t start = le32(h + START), end = le32(h + END), l0 = le32(h + LOOP_START), l1 = le32(h + LOOP_END);
	if (h[TYPE] & COMPRESSED || start > end || end > sf->frames)
		return 0;
	return l0 == l1 || (l0 >= start && l0 < l1 && l1 <= end);
}

int sf2_open(Sf2 *sf, const uint8_t *data, size_t size)
{
	memset(sf, 0, sizeof *sf);
	if (size < 12 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "sfbk", 4) != 0)
		return -1;
	size_t sdta = find_chunk(data, 12, size, "LIST", "sdta"), pdta = find_chunk(data, 12, size, "LIST", "pdta");
	size_t smpl = sdta ? find_chunk(data, sdta + 12, chunk_end(data, sdta), "smpl", NULL) : 0;
	size_t shdr = pdta ? find_chunk(data, pdta + 12, chunk_end(data, pdta), "shdr", NULL) : 0;
	if (!smpl || !shdr || le32(data + shdr + 4) < SHDR_SIZE)
		return -1;
	sf->data = data;
	sf->size = size;
	sf->sdta = sdta;
	sf->sdta_size = chunk_end(data, sdta) - sdta;
	sf->smpl = smpl + 8;
	sf->frames = le32(data + smpl + 4) / 2;
	sf->shdr = shdr + 8;
	sf->nsamples = (int)(le32(data + shdr + 4) / SHDR_SIZE) - 1;
	sf->used = calloc((size_t)sf->nsamples + 1, 1);
	return sf->used ? 0 : -1;
}

void sf2_close(Sf2 *sf)
{
	free(sf->used);
	memset(sf, 0, sizeof *sf);
}

int sf2_use(Sf2 *sf, uint32_t first, uint32_t last)
{
	int found = 0;
	for (int i = 0; i < sf->nsamples; i++) {
		const uint8_t *h = sf->data + sf->shdr + (size_t)i * SHDR_SIZE;
		uint32_t start = le32(h + START), end = le32(h + END);
		if (first < start || first >= end)
			continue;
		if (!header_ok(sf, h) || last >= end + TAIL)
			return -1; /* compressed, damaged, or read past the data that would be kept */
		sf->used[i] = 1;
		found = 1;
	}
	return found ? 0 : -1;
}

int sf2_used_count(const Sf2 *sf)
{
	int n = 0;
	for (int i = 0; i < sf->nsamples; i++)
		n += sf->used[i];
	return n;
}

/* Frames kept for a sample: its data and the silence after them. */
static size_t kept_frames(const Sf2 *sf, const uint8_t *h)
{
	size_t start = le32(h + START), end = (size_t)le32(h + END) + TAIL;
	return (end < sf->frames ? end : sf->frames) - start;
}

/* Copies the used samples to `to` one after the other and corrects the headers hdr[] (a copy of the original ones). */
static void move_samples(const Sf2 *sf, uint8_t *to, uint8_t *hdr)
{
	uint32_t at = 0;
	for (int i = 0; i < sf->nsamples; i++) {
		uint8_t *h = hdr + (size_t)i * SHDR_SIZE;
		uint32_t start = le32(h + START), end = le32(h + END);
		if (!sf->used[i]) {
			memset(h + START, 0, 16);
			continue;
		}
		size_t frames = kept_frames(sf, h);
		memcpy(to + (size_t)at * 2, sf->data + sf->smpl + (size_t)start * 2, frames * 2);
		int loop = le32(h + LOOP_START) != le32(h + LOOP_END);
		put_le32(h + LOOP_START, loop ? le32(h + LOOP_START) - start + at : at);
		put_le32(h + LOOP_END, loop ? le32(h + LOOP_END) - start + at : at);
		put_le32(h + START, at);
		put_le32(h + END, end - start + at);
		at += (uint32_t)frames;
	}
}

uint8_t *sf2_reduced(const Sf2 *sf, size_t *size)
{
	size_t frames = 0, old_end = sf->sdta + sf->sdta_size;
	for (int i = 0; i < sf->nsamples; i++)
		if (sf->used[i])
			frames += kept_frames(sf, sf->data + sf->shdr + (size_t)i * SHDR_SIZE);
	size_t sdta_size = 12 + 8 + frames * 2; /* LIST sdta with one smpl chunk: the optional 24-bit part (sm24) goes */
	*size = sf->size - sf->sdta_size + sdta_size;
	uint8_t *out = malloc(*size);
	if (!out)
		return NULL;
	memcpy(out, sf->data, sf->sdta);
	memcpy(out + sf->sdta + sdta_size, sf->data + old_end, sf->size - old_end);
	put_le32(out + 4, (uint32_t)(*size - 8));
	uint8_t *p = out + sf->sdta;
	memcpy(p, "LIST", 4);
	put_le32(p + 4, (uint32_t)(sdta_size - 8));
	memcpy(p + 8, "sdtasmpl", 8);
	put_le32(p + 16, (uint32_t)(frames * 2));
	size_t shdr = sf->shdr > sf->sdta ? sf->shdr - sf->sdta_size + sdta_size : sf->shdr;
	move_samples(sf, p + 20, out + shdr);
	return out;
}
