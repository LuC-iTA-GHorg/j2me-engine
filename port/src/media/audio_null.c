/*
 * audio_null.c - audio backend without output (builds without SDL2): there is never a device, so
 * the mixer keeps time with the wall clock. Reliability: certain.
 */
#include "audio.h"

int audio_open(AudioRender render) { (void)render; return 0; }
void audio_close(void) {}
void audio_lock(void) {}
void audio_unlock(void) {}
