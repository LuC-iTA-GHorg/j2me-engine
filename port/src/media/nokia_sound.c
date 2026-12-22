/*
 * nokia_sound.c - com.nokia.mid.sound.Sound: a ringing tone (FORMAT_TONE) or one note of a given frequency, played by the
 * voice of tone.c. One Sound plays at a time, as on the phones: starting one stops the other. FORMAT_WAV is refused with
 * IllegalArgumentException, as by a phone without it. Not provided: setSoundListener, getConcurrentSoundCount.
 * Source: Nokia UI API 1.1, Sound (constants; IllegalArgumentException for bad data, type, loop or gain).
 * Reliability: certain for the API; the effect of the gain on the loudness is own choice (linear).
 */
#include "media.h"
#include "mixer.h"

#include <stdlib.h>

enum { FORMAT_TONE = 1 };
enum { SOUND_PLAYING = 0, SOUND_STOPPED = 1, SOUND_UNINITIALIZED = 3 };
enum { MAX_GAIN = 255 };

struct com_nokia_mid_sound_Sound {
	struct java_lang_Object super;
	ToneSong *song; /* NULL: not initialized */
	jint gain, loop;
};

#define SND(o) ((struct com_nokia_mid_sound_Sound *)(o))
#define M(n, d, f) {n, d, (RtFn)f}

static jref last; /* the Sound that the voice plays or played */

static void bad_argument(const char *msg) { rt_throw_new(&java_lang_IllegalArgumentException__class, msg); }

static int is_playing(jref self)
{
	mixer_lock();
	int on = last == self && tone_playing();
	mixer_unlock();
	return on;
}

static void stop(jref self)
{
	mixer_lock();
	if (last == self)
		tone_stop();
	mixer_unlock();
}

static void set_song(jref self, const ToneSong *song)
{
	stop(self);
	if (!SND(self)->song)
		SND(self)->song = malloc(sizeof *song);
	if (SND(self)->song)
		*SND(self)->song = *song;
	else
		rt_throw_new(&java_lang_OutOfMemoryError__class, "sound");
}

void com_nokia_mid_sound_Sound_init___3BI(jref self, jref data, jint type)
{
	ToneSong song;
	if (rt_nchk(data))
		return;
	if (type != FORMAT_TONE)
		bad_argument("sound type not supported");
	else if (ott_parse(RT_ADATA(data, uint8_t), (size_t)RT_ALEN(data), &song) != 0)
		bad_argument("not a ringing tone");
	else
		set_song(self, &song);
}

void com_nokia_mid_sound_Sound_init__IJ(jref self, jint freq, jlong ms)
{
	if (freq < 0 || freq > 13288 || ms <= 0) {
		bad_argument("tone frequency or duration");
		return;
	}
	int32_t us = ms > 2000000 ? 2000000000 : (int32_t)(ms * 1000);
	ToneSong song = {.count = 1, .notes = {{.hz = (float)freq, .volume = 1.0f, .us = us, .on_us = us}}};
	set_song(self, &song);
}

void com_nokia_mid_sound_Sound__init___3BI(jref self, jref data, jint type)
{
	SND(self)->gain = MAX_GAIN;
	com_nokia_mid_sound_Sound_init___3BI(self, data, type);
}

void com_nokia_mid_sound_Sound__init__IJ(jref self, jint freq, jlong ms)
{
	SND(self)->gain = MAX_GAIN;
	com_nokia_mid_sound_Sound_init__IJ(self, freq, ms);
}

void com_nokia_mid_sound_Sound_play__I(jref self, jint loop)
{
	if (loop < 0 || loop > 255) {
		bad_argument("sound loop");
		return;
	}
	if (!SND(self)->song)
		return;
	media_events_init(); /* the pump that keeps time without a sound card, and the end of the device */
	mixer_open_device();
	if (!last)
		rt_root_add(&last);
	media_trace("tone: %d notes, first %.0f Hz (sound %p)", SND(self)->song->count, (double)SND(self)->song->notes[0].hz, (void *)self);
	SND(self)->loop = loop;
	mixer_lock();
	last = self;
	mixer_play_tone(SND(self)->song, loop, (float)SND(self)->gain / MAX_GAIN);
	mixer_unlock();
}

void com_nokia_mid_sound_Sound_stop__(jref self) { stop(self); }
void com_nokia_mid_sound_Sound_resume__(jref self) { com_nokia_mid_sound_Sound_play__I(self, SND(self)->loop); }

static void sound_finalize(jref self) { free(SND(self)->song); }

void com_nokia_mid_sound_Sound_release__(jref self)
{
	stop(self);
	sound_finalize(self);
	SND(self)->song = NULL;
}

jint com_nokia_mid_sound_Sound_getState__(jref self)
{
	return !SND(self)->song ? SOUND_UNINITIALIZED : is_playing(self) ? SOUND_PLAYING : SOUND_STOPPED;
}

jint com_nokia_mid_sound_Sound_getGain__(jref self) { return SND(self)->gain; }

void com_nokia_mid_sound_Sound_setGain__I(jref self, jint gain)
{
	if (gain < 0 || gain > MAX_GAIN)
		bad_argument("sound gain");
	else
		SND(self)->gain = gain;
}

static const RtMethod sound_methods[] = {
	M("init", "([BI)V", com_nokia_mid_sound_Sound_init___3BI), M("init", "(IJ)V", com_nokia_mid_sound_Sound_init__IJ),
	M("play", "(I)V", com_nokia_mid_sound_Sound_play__I), M("stop", "()V", com_nokia_mid_sound_Sound_stop__),
	M("resume", "()V", com_nokia_mid_sound_Sound_resume__), M("release", "()V", com_nokia_mid_sound_Sound_release__),
	M("getState", "()I", com_nokia_mid_sound_Sound_getState__), M("getGain", "()I", com_nokia_mid_sound_Sound_getGain__),
	M("setGain", "(I)V", com_nokia_mid_sound_Sound_setGain__I),
};

RtClass com_nokia_mid_sound_Sound__class = {
	.name = "com/nokia/mid/sound/Sound", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct com_nokia_mid_sound_Sound), .methods = sound_methods,
	.nmethods = sizeof(sound_methods) / sizeof(sound_methods[0]), .init_state = RT_INIT_DONE, .finalize = sound_finalize,
};
