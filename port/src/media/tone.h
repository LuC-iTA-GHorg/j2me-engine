/*
 * tone.h - the buzzer of a phone: one voice that plays a list of notes as a square wave, and the reader of the
 * ringing tones of the Nokia Smart Messaging format (.ott), which become such a list. The voice is mixed by mixer.c.
 * Reliability: ott_parse certain (format), the sound of the voice is own design.
 */
#ifndef J2ME_TONE_H
#define J2ME_TONE_H

#include <stddef.h>
#include <stdint.h>

enum { TONE_MAX_NOTES = 512 };

typedef struct {
	float hz;        /* 0: a rest */
	float volume;    /* 0..1 */
	int32_t us;      /* length of the note, silence at its end included */
	int32_t on_us;   /* how long it sounds */
} ToneNote;

typedef struct {
	int count;
	ToneNote notes[TONE_MAX_NOTES];
} ToneSong;

/* Reads a ringing tone; 0, or -1 when the data is no ringing tone or has no note (ott.c). */
int ott_parse(const uint8_t *data, size_t size, ToneSong *song);

/* The voice (tone.c). The caller holds the lock of the mixer. */
void tone_play(const ToneSong *song, int passes, float gain); /* from the start; passes 0: for ever. The song is copied */
void tone_stop(void);
int tone_playing(void);
void tone_render(float *out, int frames);                    /* adds to interleaved stereo at AUDIO_RATE */

#endif
