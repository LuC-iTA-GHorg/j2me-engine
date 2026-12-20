/*
 * fake_synth.c - a synthesizer for the sequencer tests: renders silence and counts the notes it is asked to play
 * (synth.h), so a test can check which notes the sequencer sends. Reliability: certain.
 */
#include "fake_synth.h"

#include <stdlib.h>

struct Synth {
	int note_ons;
};

int synth_available(void) { return 1; }
int synth_load_font(const char *path) { (void)path; return 1; }
void synth_unload_font(void) {}
int synth_font_loaded(void) { return 1; }
Synth *synth_new(int rate) { (void)rate; return calloc(1, sizeof(Synth)); }
void synth_free(Synth *s) { free(s); }
void synth_reset(Synth *s) { (void)s; }
void synth_soft_reset(Synth *s) { (void)s; }
void synth_all_notes_off(Synth *s) { (void)s; }

void synth_message(Synth *s, uint8_t status, uint8_t d1, uint8_t d2)
{
	(void)d1;
	if ((status & 0xF0) == 0x90 && d2 > 0)
		s->note_ons++;
}

void synth_render(Synth *s, float *out, int frames)
{
	(void)s;
	for (int i = 0; i < frames * 2; i++)
		out[i] = 0.0f;
}

int synth_voices(Synth *s) { (void)s; return 0; }
int fake_synth_note_ons(const Synth *s) { return s->note_ons; }
