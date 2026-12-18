/*
 * synth.h - General MIDI synthesizer interface: one SoundFont shared by every instance, one instance per
 * player (16 channels each). Two implementations: synth_tsf.c (TinySoundFont, needs third_party/tsf.h) and
 * synth_none.c (no sound: players still keep time and report end of media). CMake picks one.
 * Reliability: certain (own design).
 */
#ifndef J2ME_SYNTH_H
#define J2ME_SYNTH_H

#include <stdint.h>

typedef struct Synth Synth;

/* 1 when this build can synthesize (TinySoundFont compiled in), 0 for the silent implementation. */
int synth_available(void);

/* Loads the SoundFont (.sf2) shared by all instances; 0 on failure (missing or invalid file). */
int synth_load_font(const char *path);
void synth_unload_font(void);
int synth_font_loaded(void);

/* A new instance at the given sample rate, or NULL without a SoundFont. */
Synth *synth_new(int rate);
void synth_free(Synth *s);

/* Silences every voice quickly and puts the 16 channels in their GM defaults (program 0, drums on channel 10). */
void synth_reset(Synth *s);
/* Same defaults but the sounding notes ring out (used when a loop starts again). */
void synth_soft_reset(Synth *s);
void synth_all_notes_off(Synth *s);
/* One channel message: status 0x80..0xEF. Messages without an equivalent (aftertouch) are ignored. */
void synth_message(Synth *s, uint8_t status, uint8_t d1, uint8_t d2);
/* Interleaved stereo float, overwritten (not mixed). */
void synth_render(Synth *s, float *out, int frames);
int synth_voices(Synth *s);

#endif
