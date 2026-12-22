/*
 * tone.c - the voice of tone.h: one note at a time, as the buzzer of a phone, with short ramps at both ends of a note so
 * that it does not click. Runs on the audio thread, or in mixer_pump without a device. Reliability: certain (own design).
 */
#include "tone.h"
#include "audio.h"

#define LEVEL 0.2f        /* a square wave is loud: near the level of the music */
#define RAMP_FRAMES 64

static ToneSong playing;
static int note, passes_left, active; /* passes_left -1: for ever */
static int64_t frame;                 /* inside the note */
static float phase, volume;

void tone_play(const ToneSong *song, int passes, float gain)
{
	playing = *song;
	note = 0;
	frame = 0;
	phase = 0.0f;
	volume = gain;
	passes_left = passes == 0 ? -1 : passes;
	active = playing.count > 0;
}

void tone_stop(void) { active = 0; }
int tone_playing(void) { return active; }

static int64_t to_frames(int32_t us) { return (int64_t)us * AUDIO_RATE / 1000000; }

static void next_note(void)
{
	frame = 0;
	phase = 0.0f;
	if (++note < playing.count)
		return;
	note = 0;
	if (passes_left > 0 && --passes_left == 0)
		active = 0;
}

static float sample(const ToneNote *n, int64_t on)
{
	int64_t edge = frame < on - frame ? frame : on - frame;
	if (n->hz <= 0.0f || edge <= 0)
		return 0.0f;
	float ramp = edge < RAMP_FRAMES ? (float)edge / RAMP_FRAMES : 1.0f;
	phase += n->hz / AUDIO_RATE;
	phase -= (float)(int)phase;
	return (phase < 0.5f ? LEVEL : -LEVEL) * ramp * n->volume * volume;
}

void tone_render(float *out, int frames)
{
	for (int i = 0; i < frames && active; i++) {
		const ToneNote *n = &playing.notes[note];
		float v = sample(n, to_frames(n->on_us));
		out[i * 2] += v;
		out[i * 2 + 1] += v;
		if (++frame >= to_frames(n->us))
			next_note();
	}
}
