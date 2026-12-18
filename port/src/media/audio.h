/*
 * audio.h - audio output backend: opens the default device and calls render(out, frames) from the audio
 * thread to fill interleaved stereo float. Two implementations: audio_sdl.c (SDL2) and audio_null.c (no
 * device: the mixer then follows the wall clock, see mixer.h). CMake picks one. Reliability: certain.
 */
#ifndef J2ME_AUDIO_H
#define J2ME_AUDIO_H

#define AUDIO_RATE 44100

typedef void (*AudioRender)(float *out, int frames);

/* Opens the device and starts calling render from another thread. Returns 1 on success, 0 when there is no
 * usable device (the caller then runs without sound output). Safe to call again after a success. */
int audio_open(AudioRender render);
void audio_close(void);

/* Excludes the audio thread (and so render) while held. No-ops without a device. */
void audio_lock(void);
void audio_unlock(void);

#endif
