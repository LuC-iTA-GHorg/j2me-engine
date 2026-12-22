/*
 * synth_tsf.h - what a Synth of synth_tsf.c is made of, for the build tool that looks at the voices it starts
 * (tools/j2sf2). The player uses only synth.h.
 */
#ifndef J2ME_SYNTH_TSF_H
#define J2ME_SYNTH_TSF_H

#include "synth.h"
#include "../../third_party/tsf.h"

struct Synth {
	tsf *f;
};

#endif
