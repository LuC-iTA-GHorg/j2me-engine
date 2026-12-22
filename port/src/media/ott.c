/*
 * ott.c - ringing tones of the Nokia Smart Messaging specification 3.0 (chapter 3, "Ringing tone"): a stream of bits
 * with commands, a song made of patterns, and in each pattern the instructions note, scale, style, tempo, volume.
 * Reliability: certain for the bit format (the tones of a game read to their last instruction, with the zero that ends the
 * command after it); the silence at the end of a "natural" and of a "staccato" note is own choice: the specification only
 * says that there is one. A pattern that repeats for ever is played as many times as fit in TONE_MAX_NOTES.
 */
#include "tone.h"

#include <math.h>
#include <string.h>

enum { CMD_RINGING_TONE = 0x25, CMD_SOUND = 0x1D, CMD_UNICODE = 0x22 };
enum { SONG_BASIC = 1, SONG_TEMPORARY = 2 };
enum { ID_PATTERN = 0, ID_NOTE, ID_SCALE, ID_STYLE, ID_TEMPO, ID_VOLUME };
enum { STYLE_NATURAL = 0, STYLE_CONTINUOUS, STYLE_STACCATO };

typedef struct {
	const uint8_t *data;
	size_t bits, at;
	int bad;                 /* read past the end */
	int bpm, scale, style, volume;
	struct { size_t at; int count; } patterns[4]; /* instructions of the patterns A-D, to repeat them */
} Reader;

static int bits(Reader *r, int n)
{
	int v = 0;
	if (r->at + (size_t)n > r->bits) {
		r->bad = 1;
		return 0;
	}
	for (; n > 0; n--, r->at++)
		v = v << 1 | (r->data[r->at / 8] >> (7 - r->at % 8) & 1);
	return v;
}

/* value: 0 rest, 1 C, 2 C sharp ... 10 A ... 12 B; the A of scale 0 is 440 Hz, each scale is one octave up. */
static void add_note(Reader *r, ToneSong *song, int value, int duration, int modifier)
{
	double us = 240e6 / r->bpm / (1 << duration); /* a full note is four beats */
	if (modifier == 1)
		us *= 1.5;
	else if (modifier == 2)
		us *= 1.75;
	else if (modifier == 3)
		us *= 2.0 / 3.0;
	if (song->count == TONE_MAX_NOTES)
		return;
	ToneNote *n = &song->notes[song->count++];
	n->hz = value == 0 ? 0.0f : (float)(440.0 * pow(2.0, r->scale + (value - 10) / 12.0));
	n->volume = (float)r->volume / 15.0f;
	n->us = (int32_t)us;
	n->on_us = (int32_t)(r->style == STYLE_CONTINUOUS ? us : r->style == STYLE_STACCATO ? us / 2 : us * 15 / 16);
}

static void instruction(Reader *r, ToneSong *song)
{
	static const short bpm[32] = {25, 28, 31, 35, 40, 45, 50, 56, 63, 70, 80, 90, 100, 112, 125, 140,
		160, 180, 200, 225, 250, 285, 320, 355, 400, 450, 500, 565, 635, 715, 800, 900};
	int a, b;
	switch (bits(r, 3)) {
	case ID_NOTE:
		a = bits(r, 4);
		b = bits(r, 3);
		int modifier = bits(r, 2);
		if (a > 12 || b > 5)
			r->bad = 1;
		if (!r->bad)
			add_note(r, song, a, b, modifier);
		break;
	case ID_SCALE: r->scale = bits(r, 2); break;
	case ID_STYLE: r->style = bits(r, 2); break;
	case ID_TEMPO: r->bpm = bpm[bits(r, 5)]; break;
	case ID_VOLUME: r->volume = bits(r, 4); break;
	default: r->bad = 1; break;
	}
}

static void pattern(Reader *r, ToneSong *song)
{
	if (bits(r, 3) != ID_PATTERN)
		r->bad = 1;
	int id = bits(r, 2), loop = bits(r, 4), count = bits(r, 8);
	if (count > 0) {
		r->patterns[id].at = r->at;
		r->patterns[id].count = count;
	}
	size_t after = r->at;
	for (int pass = 0; !r->bad && (loop == 15 ? song->count < TONE_MAX_NOTES : pass <= loop); pass++) {
		int before = song->count;
		r->at = r->patterns[id].at;
		for (int i = 0; i < r->patterns[id].count && !r->bad; i++)
			instruction(r, song);
		if (pass == 0 && count > 0)
			after = r->at;
		if (song->count == before)
			break; /* no note: repeating it adds nothing */
	}
	r->at = after;
}

static void sound(Reader *r, ToneSong *song)
{
	int type = bits(r, 3);
	if (type == SONG_BASIC)
		for (int title = bits(r, 4); title > 0; title--)
			bits(r, 8);
	else if (type != SONG_TEMPORARY)
		r->bad = 1;
	for (int n = bits(r, 8); n > 0 && !r->bad; n--)
		pattern(r, song);
}

int ott_parse(const uint8_t *data, size_t size, ToneSong *song)
{
	Reader r = {.data = data, .bits = size * 8, .bpm = 63, .scale = 1, .volume = 7};
	memset(song, 0, sizeof *song);
	for (int parts = bits(&r, 8); parts > 0 && !r.bad; parts--) {
		int command = bits(&r, 7);
		if (command == CMD_SOUND) {
			sound(&r, song);
			break;
		}
		if (command != CMD_RINGING_TONE && command != CMD_UNICODE)
			return -1;
		r.at = (r.at + 7) / 8 * 8; /* filler bits */
	}
	return r.bad || song->count == 0 ? -1 : 0;
}
