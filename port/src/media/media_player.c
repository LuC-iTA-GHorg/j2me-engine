/*
 * media_player.c - javax.microedition.media.Player for MIDI: the state machine of MMAPI 1.1 (UNREALIZED,
 * REALIZED, PREFETCHED, STARTED, CLOSED) over a sequencer. start() after the end of the media plays from
 * the beginning (the reaction of a PlayerListener to endOfMedia in games); stop() keeps the media time.
 * The audio thread runs the sequencer; this module touches it only with the audio lock held.
 * Source: MMAPI 1.1 (JSR-135), Player. Reliability: certain.
 */
#include "media.h"
#include "mixer.h"
#include "audio.h"

#include <stdlib.h>
#include <string.h>

#define P(o) ((struct media_MidiPlayer *)(o))

float media_gain(const struct media_MidiPlayer *p) { return p->muted ? 0.0f : (float)p->level / 100.0f; }

static int closed(jref self)
{
	if (P(self)->state != MEDIA_CLOSED)
		return 0;
	rt_throw_new(&java_lang_IllegalStateException__class, "the player is closed");
	return 1;
}

/* Called by the pump and by the state getters: the audio thread may have ended the last pass. */
void media_player_sync(struct media_MidiPlayer *p)
{
	jref self = (jref)p;
	mixer_pump(); /* without an audio device the clock advances here, so that every state and time read is current */
	if (p->state != MEDIA_STARTED || !p->seq)
		return;
	mixer_lock();
	int running = seq_running(p->seq);
	mixer_unlock();
	if (running)
		return;
	p->state = MEDIA_PREFETCHED;
	media_set_active(self, 0);
	media_post_event(self, MEDIA_EV_END);
}

void media_player_release(struct media_MidiPlayer *p)
{
	Seq *q = p->seq;
	p->seq = NULL;
	if (q) {
		mixer_lock();
		mixer_remove(q, p);
		mixer_unlock();
		seq_free(q);
	}
}

static int make_sequencer(jref self)
{
	struct media_MidiPlayer *p = P(self);
	if (p->seq)
		return 0;
	media_load_soundfont();
	Seq *q = seq_new(p->song, synth_new(AUDIO_RATE), AUDIO_RATE);
	if (!q) {
		rt_throw_new(&javax_microedition_media_MediaException__class, "cannot create the sequencer");
		return -1;
	}
	seq_set_passes(q, p->passes);
	seq_set_gain(q, media_gain(p));
	p->seq = q;
	return 0;
}

static void player_realize(jref self)
{
	if (closed(self))
		return;
	if (P(self)->state == MEDIA_UNREALIZED)
		P(self)->state = MEDIA_REALIZED;
}

static void player_prefetch(jref self)
{
	if (closed(self))
		return;
	player_realize(self);
	if (P(self)->state != MEDIA_REALIZED || make_sequencer(self) != 0)
		return;
	mixer_open_device();
	P(self)->state = MEDIA_PREFETCHED;
}

static void player_start(jref self)
{
	struct media_MidiPlayer *p = P(self);
	if (closed(self))
		return;
	media_player_sync(p);
	if (p->state == MEDIA_STARTED)
		return;
	player_prefetch(self);
	if (rt_exc)
		return;
	mixer_lock();
	seq_play(p->seq);
	int full = mixer_add(p->seq, p);
	mixer_unlock();
	if (full) {
		rt_throw_new(&javax_microedition_media_MediaException__class, "too many players are playing");
		return;
	}
	p->state = MEDIA_STARTED;
	media_trace("start: %lld ms, level %d, %s", (long long)(p->song->length_us / 1000), (int)p->level,
		synth_font_loaded() ? "SoundFont loaded" : "no SoundFont");
	media_set_active(self, 1);
	media_post_event(self, MEDIA_EV_STARTED);
}

static void stop_playing(jref self)
{
	struct media_MidiPlayer *p = P(self);
	mixer_lock();
	seq_pause(p->seq);
	mixer_remove(p->seq, p);
	mixer_unlock();
	p->state = MEDIA_PREFETCHED;
	media_set_active(self, 0);
}

static void player_stop(jref self)
{
	if (closed(self))
		return;
	media_player_sync(P(self));
	if (P(self)->state != MEDIA_STARTED)
		return;
	stop_playing(self);
	media_post_event(self, MEDIA_EV_STOPPED);
}

static void player_deallocate(jref self)
{
	struct media_MidiPlayer *p = P(self);
	if (closed(self))
		return;
	media_player_sync(p);
	if (p->state == MEDIA_STARTED)
		stop_playing(self);
	if (p->state == MEDIA_PREFETCHED) {
		media_player_release(p);
		p->state = MEDIA_REALIZED;
	}
}

static void player_close(jref self)
{
	struct media_MidiPlayer *p = P(self);
	if (p->state == MEDIA_CLOSED)
		return;
	media_player_release(p);
	if (p->song) {
		smf_free(p->song);
		free(p->song);
		p->song = NULL;
	}
	p->state = MEDIA_CLOSED;
	media_forget(self);
	media_post_event(self, MEDIA_EV_CLOSED);
}

static jint player_get_state(jref self)
{
	media_player_sync(P(self));
	return P(self)->state;
}

static jlong player_get_duration(jref self)
{
	return closed(self) ? 0 : P(self)->song->length_us;
}

static jlong player_get_time(jref self)
{
	struct media_MidiPlayer *p = P(self);
	if (closed(self) || !p->seq)
		return 0;
	media_player_sync(p);
	mixer_lock();
	jlong us = seq_position_us(p->seq);
	mixer_unlock();
	return us;
}

static jlong player_set_time(jref self, jlong us)
{
	struct media_MidiPlayer *p = P(self);
	if (closed(self))
		return 0;
	if (p->state == MEDIA_UNREALIZED) {
		rt_throw_new(&java_lang_IllegalStateException__class, "the player is not realized");
		return 0;
	}
	if (make_sequencer(self) != 0)
		return 0;
	mixer_lock();
	seq_seek(p->seq, us);
	jlong now = seq_position_us(p->seq);
	mixer_unlock();
	return now;
}

static void player_set_loops(jref self, jint count)
{
	struct media_MidiPlayer *p = P(self);
	if (closed(self))
		return;
	if (count == 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "the loop count must not be 0");
		return;
	}
	media_player_sync(p);
	if (p->state == MEDIA_STARTED) {
		rt_throw_new(&java_lang_IllegalStateException__class, "the player is started");
		return;
	}
	p->passes = count < 0 ? -1 : count;
	if (p->seq) {
		mixer_lock();
		seq_set_passes(p->seq, p->passes);
		mixer_unlock();
	}
}

static jref player_content_type(jref self)
{
	return closed(self) ? NULL : rt_string_from_utf8("audio/midi");
}

static void player_add_listener(jref self, jref l)
{
	struct media_MidiPlayer *p = P(self);
	if (closed(self))
		return;
	if (!l) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "the listener is null");
		return;
	}
	int free_slot = -1;
	for (int i = 0; i < MEDIA_MAX_LISTENERS; i++) {
		if (p->listeners[i] == l)
			return;
		if (!p->listeners[i] && free_slot < 0)
			free_slot = i;
	}
	if (free_slot >= 0)
		p->listeners[free_slot] = l;
}

static void player_remove_listener(jref self, jref l)
{
	if (closed(self))
		return;
	for (int i = 0; i < MEDIA_MAX_LISTENERS; i++)
		if (P(self)->listeners[i] == l)
			P(self)->listeners[i] = NULL;
}

extern jref media_player_get_control(jref self, jref name);
extern jref media_player_get_controls(jref self);

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod player_methods[] = {
	M("realize", "()V", player_realize), M("prefetch", "()V", player_prefetch), M("start", "()V", player_start),
	M("stop", "()V", player_stop), M("deallocate", "()V", player_deallocate), M("close", "()V", player_close),
	M("getState", "()I", player_get_state), M("getDuration", "()J", player_get_duration),
	M("getMediaTime", "()J", player_get_time), M("setMediaTime", "(J)J", player_set_time),
	M("setLoopCount", "(I)V", player_set_loops), M("getContentType", "()Ljava/lang/String;", player_content_type),
	M("addPlayerListener", "(Ljavax/microedition/media/PlayerListener;)V", player_add_listener),
	M("removePlayerListener", "(Ljavax/microedition/media/PlayerListener;)V", player_remove_listener),
	M("getControl", "(Ljava/lang/String;)Ljavax/microedition/media/Control;", media_player_get_control),
	M("getControls", "()[Ljavax/microedition/media/Control;", media_player_get_controls),
};
static const uint16_t player_refs[] = {
	(uint16_t)offsetof(struct media_MidiPlayer, listeners[0]), (uint16_t)offsetof(struct media_MidiPlayer, listeners[1]),
	(uint16_t)offsetof(struct media_MidiPlayer, listeners[2]), (uint16_t)offsetof(struct media_MidiPlayer, listeners[3]),
	(uint16_t)offsetof(struct media_MidiPlayer, volume),
};
static RtClass *const player_ifaces[] = {&javax_microedition_media_Player__class};

static void player_finalize(jref self)
{
	struct media_MidiPlayer *p = P(self);
	media_forget(self);
	media_player_release(p);
	if (p->song) {
		smf_free(p->song);
		free(p->song);
		p->song = NULL;
	}
}

RtClass media_MidiPlayer__class = {
	.name = "j2me/media/MidiPlayer", .super = &java_lang_Object__class, .interfaces = player_ifaces, .ninterfaces = 1,
	.size = sizeof(struct media_MidiPlayer), .refs = player_refs, .nrefs = sizeof(player_refs) / sizeof(player_refs[0]),
	.methods = player_methods, .nmethods = sizeof(player_methods) / sizeof(player_methods[0]),
	.init_state = RT_INIT_DONE, .finalize = player_finalize,
};
