/*
 * tone_test.c - the reader of Nokia ringing tones (ott.c) and the voice that plays them (tone.c), without a device.
 * The tones are written here bit by bit, from the Smart Messaging specification 3.0. Reliability: certain.
 */
#include "check.h"
#include "mixer.h"
#include "audio.h"

#include <math.h>
#include <string.h>

typedef struct { uint8_t data[64]; int bits; } BitWriter;

static void put(BitWriter *w, int value, int n)
{
	while (n-- > 0) {
		w->data[w->bits / 8] |= (uint8_t)((value >> n & 1) << (7 - w->bits % 8));
		w->bits++;
	}
}

/* Command parts, ringing tone, sound, temporary song without a title, one pattern played loop + 1 times. */
static void begin(BitWriter *w, int loop, int instructions)
{
	memset(w, 0, sizeof *w);
	put(w, 2, 8), put(w, 0x25, 7), put(w, 0, 1), put(w, 0x1D, 7), put(w, 2, 3), put(w, 1, 8);
	put(w, 0, 3), put(w, 0, 2), put(w, loop, 4), put(w, instructions, 8);
}

static void note(BitWriter *w, int value, int duration, int modifier)
{
	put(w, 1, 3), put(w, value, 4), put(w, duration, 3), put(w, modifier, 2);
}

static int parse(const BitWriter *w, ToneSong *s) { return ott_parse(w->data, (size_t)(w->bits + 7) / 8, s); }

static void test_notes(ToneSong *s)
{
	BitWriter w;
	begin(&w, 0, 6);
	put(&w, 4, 3), put(&w, 14, 5);  /* tempo 125 */
	put(&w, 3, 3), put(&w, 1, 2);   /* continuous */
	put(&w, 2, 3), put(&w, 2, 2);   /* scale 2: A is 1760 Hz */
	note(&w, 10, 5, 0);             /* A, 1/32 */
	note(&w, 0, 4, 1);              /* rest, dotted 1/16 */
	note(&w, 1, 2, 3);              /* C, 2/3 of 1/4 */
	CHECK_EQ(parse(&w, s), 0);
	CHECK_EQ(s->count, 3);
	CHECK(fabs(s->notes[0].hz - 1760.0) < 0.1);
	CHECK_EQ(s->notes[0].us, 60000);
	CHECK_EQ(s->notes[0].on_us, 60000);
	CHECK(s->notes[1].hz == 0.0f);
	CHECK_EQ(s->notes[1].us, 180000);
	CHECK(fabs(s->notes[2].hz - 1046.5) < 0.1);
	CHECK_EQ(s->notes[2].us, 320000);
}

static void test_loops_and_errors(ToneSong *s)
{
	BitWriter w;
	begin(&w, 2, 1), note(&w, 10, 2, 0);
	CHECK_EQ(parse(&w, s), 0);
	CHECK_EQ(s->count, 3);
	begin(&w, 15, 1), note(&w, 10, 2, 0); /* for ever: as many as fit */
	CHECK_EQ(parse(&w, s), 0);
	CHECK_EQ(s->count, TONE_MAX_NOTES);
	begin(&w, 0, 3), note(&w, 10, 2, 0);  /* two instructions are missing */
	CHECK_EQ(parse(&w, s), -1);
	begin(&w, 0, 1), note(&w, 15, 2, 0);  /* no such note */
	CHECK_EQ(parse(&w, s), -1);
	CHECK_EQ(ott_parse((const uint8_t *)"RIFF", 4, s), -1);
	CHECK_EQ(ott_parse(NULL, 0, s), -1);
}

/* Frames until the voice stops, and the times the wave goes up through zero. */
static int play(const ToneSong *s, int passes, int *cycles)
{
	static float out[64 * 2];
	int frames = 0;
	float last = 0.0f;
	*cycles = 0;
	mixer_play_tone(s, passes, 1.0f);
	while (tone_playing() && frames < 10 * AUDIO_RATE) {
		mixer_render(out, 64);
		for (int i = 0; i < 64; i++) {
			if (last <= 0.0f && out[i * 2] > 0.0f)
				++*cycles;
			last = out[i * 2];
		}
		frames += 64;
	}
	return frames;
}

static void test_voice(void)
{
	int cycles;
	ToneSong s = {.count = 1, .notes = {{.hz = 441.0f, .volume = 1.0f, .us = 1000000, .on_us = 1000000}}};
	int frames = play(&s, 1, &cycles);
	CHECK(frames >= AUDIO_RATE && frames < AUDIO_RATE + 64);
	CHECK(cycles >= 440 && cycles <= 442);
	CHECK(play(&s, 2, &cycles) >= 2 * AUDIO_RATE);
	CHECK(play(&s, 0, &cycles) >= 10 * AUDIO_RATE); /* for ever */
	CHECK(tone_playing());
	tone_stop();
	CHECK(!tone_playing());
}

int main(void)
{
	static ToneSong song;
	test_notes(&song);
	test_loops_and_errors(&song);
	test_voice();
	return checks_report("tone_test");
}
