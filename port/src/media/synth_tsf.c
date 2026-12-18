/*
 * synth_tsf.c - General MIDI synthesizer on TinySoundFont (Bernhard Schelling, MIT). The SoundFont is
 * loaded once; each Synth is a tsf_copy that shares its samples (reference counted: copies and frees
 * happen with the audio thread locked out). The channel set-up and the message mapping follow the
 * sequencer of the 7thlevel-engine (same author). Reliability: certain.
 */
#include "synth.h"
#include "../../third_party/tsf.h"

#include <stdlib.h>

#define CHANNELS 16
#define DRUM_CHANNEL 9
#define MAX_VOICES 64
#define GAIN_DB (-3.0f) /* at 0 dB the densest music exceeds full scale */

struct Synth {
	tsf *f;
};

static tsf *font;

int synth_available(void) { return 1; }

int synth_load_font(const char *path)
{
	synth_unload_font();
	font = tsf_load_filename(path);
	return font != NULL;
}

void synth_unload_font(void)
{
	if (font)
		tsf_close(font);
	font = NULL;
}

int synth_font_loaded(void) { return font != NULL; }

Synth *synth_new(int rate)
{
	if (!font)
		return NULL;
	Synth *s = malloc(sizeof(*s));
	if (!s)
		return NULL;
	s->f = tsf_copy(font);
	if (!s->f) {
		free(s);
		return NULL;
	}
	tsf_set_output(s->f, TSF_STEREO_INTERLEAVED, rate, GAIN_DB);
	tsf_set_max_voices(s->f, MAX_VOICES); /* no allocation while rendering */
	synth_soft_reset(s);
	return s;
}

void synth_free(Synth *s)
{
	if (!s)
		return;
	tsf_close(s->f);
	free(s);
}

void synth_soft_reset(Synth *s)
{
	for (int ch = 0; ch < CHANNELS; ch++) {
		tsf_channel_midi_control(s->f, ch, 121, 0); /* reset all controllers */
		tsf_channel_set_presetnumber(s->f, ch, 0, ch == DRUM_CHANNEL);
		tsf_channel_set_volume(s->f, ch, 100.0f / 127.0f); /* GM default channel volume */
	}
}

void synth_reset(Synth *s)
{
	tsf_reset(s->f);
	synth_soft_reset(s);
}

void synth_all_notes_off(Synth *s) { tsf_note_off_all(s->f); }

void synth_message(Synth *s, uint8_t status, uint8_t d1, uint8_t d2)
{
	int ch = status & 0x0F;
	switch (status & 0xF0) {
	case 0x80: tsf_channel_note_off(s->f, ch, d1); break;
	case 0x90:
		if (d2)
			tsf_channel_note_on(s->f, ch, d1, d2 / 127.0f);
		else
			tsf_channel_note_off(s->f, ch, d1);
		break;
	case 0xB0: tsf_channel_midi_control(s->f, ch, d1, d2); break;
	case 0xC0: tsf_channel_set_presetnumber(s->f, ch, d1, ch == DRUM_CHANNEL); break;
	case 0xE0: tsf_channel_set_pitchwheel(s->f, ch, d1 | d2 << 7); break;
	default: break; /* aftertouch and channel pressure: TinySoundFont has no equivalent */
	}
}

void synth_render(Synth *s, float *out, int frames) { tsf_render_float(s->f, out, frames, 0); }

int synth_voices(Synth *s) { return tsf_active_voice_count(s->f); }
