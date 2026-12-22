/*
 * compare_audio.c - sound of a game with the whole SoundFont and with the one reduced by j2sf2 (docs/AUDIO.md, section 3):
 *   compare_audio <game.jar> <whole.sf2> <reduced.sf2>
 * Renders every MIDI file of the JAR, played twice in a row, with three SoundFonts: the whole one; the whole one with
 * every sample that the reduced file does not keep overwritten where it is (written as <reduced.sf2>.inplace);
 * the reduced one. The second must be equal bit for bit: no voice reads a removed sample. Reliability: certain.
 */
#include "bytes.h"
#include "j2sf2.h"
#include "seq.h"
#include "synth.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RATE = 44100, BLOCK = 1024, SHDR = 46, TAIL = 46 };

static size_t frames_of(const SmfSong *s) { return (size_t)((2 * s->length_us / 1e6 + 2.5) * RATE); }

/* The song twice with its release tail; the SoundFont is the one loaded now. */
static float *render(const SmfSong *song)
{
	size_t n = frames_of(song);
	float *out = calloc(n * 2, sizeof(float));
	Seq *q = seq_new(song, synth_new(RATE), RATE);
	seq_set_passes(q, 2);
	seq_play(q);
	for (size_t at = 0; at < n; at += BLOCK)
		seq_render(q, out + 2 * at, (int)(n - at < BLOCK ? n - at : BLOCK));
	seq_free(q);
	return out;
}

/* Overwrites in `whole` the frames of the samples that `reduced` left empty. */
static void spoil_unused(uint8_t *data, const Sf2 *whole, const Sf2 *reduced)
{
	uint8_t *keep = calloc(whole->frames, 1);
	size_t spoiled = 0;
	for (int i = 0; i < whole->nsamples; i++) {
		const uint8_t *h = data + whole->shdr + i * SHDR;
		if (rd_le32(reduced->data + reduced->shdr + i * SHDR + 24) != 0)
			for (size_t f = rd_le32(h + 20); f < (size_t)rd_le32(h + 24) + TAIL && f < whole->frames; f++)
				keep[f] = 1;
	}
	for (size_t f = 0; f < whole->frames; f++)
		if (!keep[f]) {
			data[whole->smpl + 2 * f] = data[whole->smpl + 2 * f + 1] = 0x55;
			spoiled++;
		}
	printf("in place: %u of %u frames overwritten\n", (unsigned)spoiled, (unsigned)whole->frames);
	free(keep);
}

/* Largest difference between the songs with this SoundFont and the reference. */
static void compare(const char *what, const char *font, const JarSongs *songs, float *const *reference)
{
	if (!synth_load_font(font))
		exit(1);
	for (int k = 0; k < songs->count; k++) {
		float *now = render(&songs->songs[k]), worst = 0, peak = 0;
		size_t n = frames_of(&songs->songs[k]) * 2;
		for (size_t i = 0; i < n; i++) {
			worst = fmaxf(worst, fabsf(now[i] - reference[k][i]));
			peak = fmaxf(peak, fabsf(now[i]));
		}
		printf("%s, song %d (%.1f s): %s, largest difference %.3g, peak %.3f\n", what, k, songs->songs[k].length_us / 1e6,
			memcmp(now, reference[k], n * sizeof(float)) ? "different" : "equal bit for bit", worst, peak);
		free(now);
	}
}

int main(int argc, char **argv)
{
	Zip z;
	JarSongs songs;
	Sf2 whole, reduced;
	size_t whole_size, reduced_size;
	char spoiled[1024];
	if (argc != 4 || zip_open(&z, argv[1]) != 0 || jar_songs_read(&z, &songs) != 0)
		return 1;
	uint8_t *a = read_file_bytes(argv[2], &whole_size), *b = read_file_bytes(argv[3], &reduced_size);
	if (!a || !b || sf2_open(&whole, a, whole_size) != 0 || sf2_open(&reduced, b, reduced_size) != 0 || !synth_load_font(argv[2]))
		return 1;
	float **reference = calloc((size_t)songs.count, sizeof *reference);
	for (int k = 0; k < songs.count; k++)
		reference[k] = render(&songs.songs[k]);
	spoil_unused(a, &whole, &reduced);
	snprintf(spoiled, sizeof spoiled, "%s.inplace", argv[3]);
	FILE *f = fopen(spoiled, "wb");
	if (!f || fwrite(a, 1, whole_size, f) != whole_size || fclose(f) != 0)
		return 1;
	compare("in place", spoiled, &songs, reference);
	compare("reduced", argv[3], &songs, reference);
	return 0;
}
