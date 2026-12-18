/*
 * synth_none.c - synthesizer without sound, used when the build has no third_party/tsf.h. Players keep time
 * and report end of media as usual; nothing is rendered. Reliability: certain.
 */
#include "synth.h"

int synth_available(void) { return 0; }
int synth_load_font(const char *path) { (void)path; return 0; }
void synth_unload_font(void) {}
int synth_font_loaded(void) { return 0; }
Synth *synth_new(int rate) { (void)rate; return 0; }
void synth_free(Synth *s) { (void)s; }
void synth_reset(Synth *s) { (void)s; }
void synth_soft_reset(Synth *s) { (void)s; }
void synth_all_notes_off(Synth *s) { (void)s; }
void synth_message(Synth *s, uint8_t status, uint8_t d1, uint8_t d2) { (void)s, (void)status, (void)d1, (void)d2; }
void synth_render(Synth *s, float *out, int frames) { (void)s, (void)out, (void)frames; }
int synth_voices(Synth *s) { (void)s; return 0; }
