/*
 * sf2_test.c - tests of the j2sf2 tool: the MIDI files found inside a JAR entry, the samples their notes use, the
 * layout of the reduced SoundFont and its sound against the whole one. The JAR, the music and the SoundFont are built
 * here. Usage: sf2_test <folder for the two .sf2 files>. Reliability: certain.
 */
#include "check.h"
#include "inflate.h"
#include "j2sf2.h"
#include "sf2_builder.h"
#include "smf_builder.h"
#include "synth_tsf.h"

#include <math.h>
#include <stdlib.h>

enum { RATE = 44100, HALF = RATE / 2 };

/* One note with the given program. */
static void one_note(SmfBuilder *b, unsigned program, unsigned key)
{
	uint8_t change[3] = {0, 0xC0, (uint8_t)program};
	sb_begin(b, 0, 1, 96);
	sb_track(b);
	sb_put(b, change, 3);
	sb_event3(b, 0, 0x90, key, 100);
	sb_event3(b, 48, 0x80, key, 0);
	sb_end_track(b, 0);
}

/* A JAR with one stored entry: two MIDI files between other bytes, and an "MThd" that is no MIDI file. */
static void jar_with_songs(Zip *z, ZipEntry *e, uint8_t *data)
{
	SmfBuilder a, b;
	size_t at = 30;
	one_note(&a, 1, 60);
	one_note(&b, 3, 72);
	memset(data, 0, 1024);
	memcpy(data, "PK\3\4", 4);
	memcpy(data + at + 7, a.data, a.len);
	memcpy(data + at + 7 + a.len, b.data, b.len);
	memcpy(data + at + 500, "MThd", 4);
	*e = (ZipEntry){.name = "r0", .size = 600, .comp_size = 600, .crc = crc32_zip(data + at, 600)};
	*z = (Zip){.data = data, .size = 1024, .entries = e, .count = 1};
}

static void write_file(const char *path, const uint8_t *data, size_t size)
{
	FILE *f = fopen(path, "wb");
	CHECK(f && fwrite(data, 1, size, f) == size);
	if (f)
		fclose(f);
}

/* Both songs, half a second each. */
static float *play(const char *font, const JarSongs *songs)
{
	float *out = calloc((size_t)songs->count * RATE, sizeof(float));
	CHECK(synth_load_font(font));
	Synth *s = synth_new(RATE);
	CHECK(s != NULL);
	for (int i = 0; s && i < songs->count; i++) {
		synth_reset(s);
		for (size_t k = 0; k < songs->songs[i].count; k++) {
			const SmfEvent *e = &songs->songs[i].events[k];
			if ((e->status & 0xF0) != 0x80)
				synth_message(s, e->status, e->d1, e->d2);
		}
		synth_render(s, out + i * RATE, HALF);
	}
	synth_free(s);
	synth_unload_font();
	return out;
}

static void check_layout(const Sf2 *sf, const uint8_t *small, size_t size)
{
	Sf2 r;
	CHECK_EQ(size, sf->size - 2 * 2 * SF2_STEP);
	CHECK_EQ(sf2_open(&r, small, size), 0);
	CHECK_EQ(r.nsamples, SF2_SAMPLES);
	CHECK_EQ(r.frames, 2 * SF2_STEP);
	CHECK(!memcmp(small + r.smpl, sf->data + sf->smpl + 2 * SF2_STEP, 2 * SF2_STEP));
	CHECK(!memcmp(small + r.smpl + 2 * SF2_STEP, sf->data + sf->smpl + 6 * SF2_STEP, 2 * SF2_STEP));
	/* the headers of the used samples, from the first number to the loop, moved together; the others empty */
	static const uint32_t start[SF2_SAMPLES] = {0, 0, 0, SF2_STEP}, len[SF2_SAMPLES] = {0, SF2_FRAMES, 0, SF2_FRAMES};
	for (int i = 0; i < SF2_SAMPLES; i++) {
		const uint8_t *h = small + r.shdr + i * 46 + 20;
		uint32_t want[4] = {start[i], start[i] + len[i], len[i] ? start[i] + 100 : 0, len[i] ? start[i] + 600 : 0};
		for (int k = 0; k < 4; k++)
			CHECK_EQ(h[4 * k] | h[4 * k + 1] << 8, want[k]);
	}
	sf2_close(&r);
}

static void bad_input(const uint8_t *font, size_t size)
{
	Sf2 sf;
	CHECK(sf2_open(&sf, font, 11) != 0);
	CHECK(sf2_open(&sf, (const uint8_t *)"RIFF\4\0\0\0WAVE", 12) != 0);
	CHECK(sf2_open(&sf, font, size / 2) != 0);
	CHECK_EQ(sf2_open(&sf, font, size), 0);
	CHECK(sf2_use(&sf, SF2_FRAMES + 10, SF2_FRAMES + 20) != 0); /* between two samples */
	CHECK(sf2_use(&sf, 0, SF2_STEP) != 0);                      /* past the silence of the first */
	CHECK_EQ(sf2_used_count(&sf), 0);
	sf2_close(&sf);
}

int main(int argc, char **argv)
{
	static Sf2Builder font;
	static uint8_t jar[1024];
	char whole[1024], reduced[1024];
	Zip z;
	ZipEntry entry;
	JarSongs songs;
	Sf2 sf;
	size_t size = 0;
	const char *why = NULL;
	snprintf(whole, sizeof whole, "%s/whole.sf2", argc > 1 ? argv[1] : ".");
	snprintf(reduced, sizeof reduced, "%s/reduced.sf2", argc > 1 ? argv[1] : ".");
	fb_build(&font);
	write_file(whole, font.data, font.len);
	jar_with_songs(&z, &entry, jar);
	CHECK_EQ(jar_songs_read(&z, &songs), 0);
	CHECK_EQ(songs.count, 2);
	CHECK_EQ(sf2_open(&sf, font.data, font.len), 0);
	uint8_t *small = sf2_reduce(&songs, whole, font.data, font.len, &size, &why);
	CHECK(small != NULL);
	check_layout(&sf, small, size);
	write_file(reduced, small, size);
	float *a = play(whole, &songs), *b = play(reduced, &songs), peak = 0, diff = 0;
	for (int i = 0; i < songs.count * RATE; i++) {
		peak = fmaxf(peak, fabsf(a[i]));
		diff = fmaxf(diff, fabsf(a[i] - b[i]));
	}
	CHECK(peak > 0.01f);
	CHECK(diff < 1.0f / 65536); /* half a step of 16-bit audio: positions round differently at other offsets */
	bad_input(font.data, font.len);
	CHECK(sf2_reduce(&(JarSongs){0}, whole, font.data, font.len, &size, &why) == NULL); /* no music: nothing to reduce to */
	free(a), free(b), free(small);
	sf2_close(&sf);
	jar_songs_free(&songs);
	return checks_report("sf2_test");
}
