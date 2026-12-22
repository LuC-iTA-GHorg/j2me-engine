/*
 * sf2_reduce.c - which samples of a SoundFont the songs use (see j2sf2.h). Plays the notes on the synthesizer of the
 * engine (no rendering) and keeps the samples of the voices that start. One pass per song is enough: the only
 * thing that selects a sample is the preset of the channel with the key and velocity, and at every loop, restart
 * and seek seq.c puts the presets back with synth_soft_reset. Reliability: certain.
 */
#include "j2sf2.h"
#include "synth_tsf.h"

#include <stdio.h>
#include <stdlib.h>

/* 0, or -1 when a voice reads something that is not a sample of the file. */
static int use_song(Sf2 *sf, Synth *s, const SmfSong *song)
{
	uint32_t first, last;
	synth_soft_reset(s);
	for (size_t i = 0; i < song->count; i++) {
		synth_message(s, song->events[i].status, song->events[i].d1, song->events[i].d2);
		while (tsf_take_voice(s->f, &first, &last))
			if (sf2_use(sf, first, last) != 0)
				return -1;
	}
	return 0;
}

uint8_t *sf2_reduce(const JarSongs *songs, const char *font_path, const uint8_t *font, size_t size, size_t *out_size, const char **why)
{
	Sf2 sf;
	*why = "its layout is not supported";
	if (sf2_open(&sf, font, size) != 0)
		return NULL;
	Synth *s = synth_load_font(font_path) ? synth_new(44100) : NULL;
	uint8_t *out = NULL;
	int ok = s != NULL;
	for (int i = 0; ok && i < songs->count; i++)
		ok = use_song(&sf, s, &songs->songs[i]) == 0;
	if (ok && sf2_used_count(&sf) == 0)
		*why = "the JAR has no MIDI music";
	else if (ok && (out = sf2_reduced(&sf, out_size)) == NULL)
		*why = "out of memory";
	if (out)
		printf("j2sf2: %d MIDI files, %d of %d samples, %u -> %u bytes\n", songs->count, sf2_used_count(&sf), sf.nsamples,
			(unsigned)size, (unsigned)*out_size);
	synth_free(s);
	synth_unload_font();
	sf2_close(&sf);
	return out;
}

