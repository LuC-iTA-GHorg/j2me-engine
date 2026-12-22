/*
 * tsf_voices.c - TinySoundFont compiled for the j2sf2 tool, with a look at its voices (see j2sf2.h). The structures
 * of the voices are visible only where the implementation is: this file takes the place of src/media/tsf_impl.c.
 * Warnings are off here, as there. Reliability: certain.
 */
#define TSF_IMPLEMENTATION
#include "j2sf2.h"

int tsf_take_voice(tsf *f, uint32_t *first, uint32_t *last)
{
	for (int i = 0; i < f->voiceNum; i++) {
		struct tsf_voice *v = &f->voices[i];
		if (v->playingPreset == -1)
			continue;
		*first = v->region->offset;
		*last = v->loopStart < v->loopEnd && v->loopEnd + 1 > v->region->end ? v->loopEnd + 1 : v->region->end;
		v->playingPreset = -1;
		return 1;
	}
	return 0;
}
