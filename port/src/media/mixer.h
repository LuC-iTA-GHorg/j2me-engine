/*
 * mixer.h - mixes the running sequencers and the tone voice into the audio device and collects their end-of-media reports.
 * With a device, SDL's audio thread calls mixer_render; without one (no SDL2 in the build, no sound card, a
 * headless test) mixer_pump renders into a scratch buffer at the pace of the wall clock, so that players
 * keep time and finish all the same. Functions marked "lock held" are called between mixer_lock and
 * mixer_unlock; the others take the lock themselves. Reliability: certain (own design).
 */
#ifndef J2ME_MIXER_H
#define J2ME_MIXER_H

#include "seq.h"
#include "tone.h"

#define MIXER_MAX 16

void mixer_lock(void);
void mixer_unlock(void);

/* Opens the audio device on the first call (once); returns 1 if sound will be heard. */
int mixer_open_device(void);
void mixer_shutdown(void);

/* Lock held. Registers a sequencer (idempotent); owner comes back from mixer_pop_eom. -1 when full. */
int mixer_add(Seq *q, void *owner);
/* Lock held. Removes the sequencer and any end-of-media report of its owner. */
void mixer_remove(Seq *q, void *owner);

/* Lock held. Plays a list of notes on the one voice of tone.c, in place of the one before. */
void mixer_play_tone(const ToneSong *song, int passes, float gain);

/* The owner of a sequencer that reached its end of media since the last call, or NULL. */
void *mixer_pop_eom(void);

/* Game thread, once per frame: advances the wall-clock rendering when there is no device. */
void mixer_pump(void);

/* Renders frames of mixed audio (the device callback; also used by offline tools). No locking. */
void mixer_render(float *out, int frames);

#endif
