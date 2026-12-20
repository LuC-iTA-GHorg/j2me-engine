/*
 * fake_synth.h - the counting synthesizer of the sequencer tests (fake_synth.c). Reliability: certain.
 */
#ifndef J2ME_TEST_FAKE_SYNTH_H
#define J2ME_TEST_FAKE_SYNTH_H

#include "synth.h"

int fake_synth_note_ons(const Synth *s); /* note-on messages (velocity > 0) received so far */

#endif
