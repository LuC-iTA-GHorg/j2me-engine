/*
 * seq.h - sample-accurate MIDI sequencer: plays an SmfSong on a Synth (or silently when there is none),
 * counts passes (loops) and reports the end of media. Runs on the audio thread: the owner locks the audio
 * device around every call. Reliability: certain (own design).
 */
#ifndef J2ME_SEQ_H
#define J2ME_SEQ_H

#include "smf.h"
#include "synth.h"

typedef struct Seq Seq;

enum { SEQ_EOM = 1 }; /* flag returned by seq_render: the last pass ended during this call */

/* The song must outlive the sequencer. synth may be NULL (silent timing); the sequencer owns it. */
Seq *seq_new(const SmfSong *song, Synth *synth, int rate);
void seq_free(Seq *q);

void seq_set_passes(Seq *q, int passes);   /* total plays: n >= 1, or -1 for ever (default 1) */
void seq_set_gain(Seq *q, float gain);     /* 0..1, applied when mixing */
void seq_play(Seq *q);                     /* from the current position; from the start if the song has ended */
void seq_pause(Seq *q);                    /* holds the position, silences the notes */
void seq_seek(Seq *q, int64_t us);         /* sets the position; sets up channels but starts no note */
int64_t seq_position_us(const Seq *q);
int seq_running(const Seq *q);             /* events still to play */
int seq_active(const Seq *q);              /* running, or the synthesizer is still ringing out */
/* Adds frames of interleaved stereo float to mix. Returns SEQ_EOM once, when the final pass ends. */
int seq_render(Seq *q, float *mix, int frames);

#endif
