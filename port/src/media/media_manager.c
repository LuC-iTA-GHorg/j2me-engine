/*
 * media_manager.c - javax.microedition.media: Manager.createPlayer for MIDI streams, the interfaces
 * (Controllable, Control, Player, PlayerListener, control.VolumeControl; RateControl and MIDIControl are
 * names only, as the Nokia interface com.nokia.mid.sound.SoundListener), MediaException and the volume control of a
 * player. The content types that make a player are audio/midi, audio/mid, audio/x-midi and
 * audio/sp-midi (or none, for a stream that starts with "MThd"); anything else is a MediaException.
 * VolumeControl level L (0..100) scales the player's output by L / 100.
 * Source: MMAPI 1.1 (JSR-135). Reliability: certain.
 */
#include "media.h"
#include "mixer.h"
#include "jio.h"

#include <stdlib.h>
#include <string.h>

#define M(n, d, f) {n, d, (RtFn)f}
#define IFACE(M_, NAME) RtClass M_##__class = {.name = NAME, .flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT, \
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE}
#define VOL(o) ((struct media_MidiVolume *)(o))

IFACE(javax_microedition_media_Controllable, "javax/microedition/media/Controllable");
IFACE(javax_microedition_media_Control, "javax/microedition/media/Control");
IFACE(javax_microedition_media_PlayerListener, "javax/microedition/media/PlayerListener");
static RtClass *const player_ifaces[] = {&javax_microedition_media_Controllable__class};
RtClass javax_microedition_media_Player__class = {.name = "javax/microedition/media/Player",
	.interfaces = player_ifaces, .ninterfaces = 1, .flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT,
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
static RtClass *const control_ifaces[] = {&javax_microedition_media_Control__class};
#define CONTROL(M_, NAME) RtClass M_##__class = {.name = NAME, .interfaces = control_ifaces, .ninterfaces = 1, \
	.flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE}
CONTROL(javax_microedition_media_control_VolumeControl, "javax/microedition/media/control/VolumeControl");
/* Not provided (getControl gives null for them): a game that names them must still link. */
CONTROL(javax_microedition_media_control_RateControl, "javax/microedition/media/control/RateControl");
CONTROL(javax_microedition_media_control_MIDIControl, "javax/microedition/media/control/MIDIControl");
IFACE(com_nokia_mid_sound_SoundListener, "com/nokia/mid/sound/SoundListener");
RT_EXCEPTION_CLASS(javax_microedition_media_MediaException, "javax/microedition/media/MediaException", java_lang_Exception)

RtClass javax_microedition_media_Manager__class = {.name = "javax/microedition/media/Manager", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};

/* ---------------------------------------------------------------- VolumeControl */

static void apply_volume(struct media_MidiPlayer *p)
{
	if (!p->seq)
		return;
	mixer_lock();
	seq_set_gain(p->seq, media_gain(p));
	mixer_unlock();
}

static jint volume_set_level(jref self, jint level)
{
	struct media_MidiPlayer *p = (struct media_MidiPlayer *)VOL(self)->player;
	p->level = level < 0 ? 0 : level > 100 ? 100 : level;
	apply_volume(p);
	return p->level;
}

static jint volume_get_level(jref self) { return ((struct media_MidiPlayer *)VOL(self)->player)->level; }

static void volume_set_mute(jref self, jint mute)
{
	struct media_MidiPlayer *p = (struct media_MidiPlayer *)VOL(self)->player;
	p->muted = mute != 0;
	apply_volume(p);
}

static jint volume_is_muted(jref self) { return ((struct media_MidiPlayer *)VOL(self)->player)->muted; }

static const RtMethod volume_methods[] = {
	M("setLevel", "(I)I", volume_set_level), M("getLevel", "()I", volume_get_level),
	M("setMute", "(Z)V", volume_set_mute), M("isMuted", "()Z", volume_is_muted),
};
static const uint16_t volume_refs[] = {offsetof(struct media_MidiVolume, player)};
static RtClass *const volume_impl_ifaces[] = {&javax_microedition_media_control_VolumeControl__class};

RtClass media_MidiVolume__class = {
	.name = "j2me/media/MidiVolume", .super = &java_lang_Object__class, .interfaces = volume_impl_ifaces, .ninterfaces = 1,
	.size = sizeof(struct media_MidiVolume), .refs = volume_refs, .nrefs = 1,
	.methods = volume_methods, .nmethods = sizeof(volume_methods) / sizeof(volume_methods[0]), .init_state = RT_INIT_DONE,
};

static jref volume_of(jref self)
{
	struct media_MidiPlayer *p = (struct media_MidiPlayer *)self;
	if (!p->volume) {
		jref v = rt_new(&media_MidiVolume__class);
		VOL(v)->player = self;
		p->volume = v;
	}
	return p->volume;
}

/* "VolumeControl" or the full name "javax.microedition.media.control.VolumeControl". */
static int names_volume(jref name)
{
	char *n = rt_string_to_utf8(name);
	int ok = strcmp(n, "VolumeControl") == 0 || strcmp(n, "javax.microedition.media.control.VolumeControl") == 0;
	free(n);
	return ok;
}

jref media_player_get_control(jref self, jref name)
{
	struct media_MidiPlayer *p = (struct media_MidiPlayer *)self;
	if (rt_nchk(name))
		return NULL;
	if (p->state == MEDIA_CLOSED || p->state == MEDIA_UNREALIZED) {
		rt_throw_new(&java_lang_IllegalStateException__class, "the player is not realized");
		return NULL;
	}
	return names_volume(name) ? volume_of(self) : NULL;
}

jref media_player_get_controls(jref self)
{
	RT_NATIVE_FRAME(F, r, 2, "media_player_get_controls");
	struct media_MidiPlayer *p = (struct media_MidiPlayer *)self;
	r[0] = self;
	if (p->state == MEDIA_CLOSED || p->state == MEDIA_UNREALIZED) {
		rt_throw_new(&java_lang_IllegalStateException__class, "the player is not realized");
	} else {
		r[1] = rt_new_array(rt_array_of(&javax_microedition_media_Control__class), 1);
		RT_ADATA(r[1], jref)[0] = volume_of(self);
	}
	rt_leave(&F);
	return r[1];
}

/* ---------------------------------------------------------------- Manager */

static int is_midi_type(jref type)
{
	char *t = rt_string_to_utf8(type);
	int ok = strcmp(t, "audio/midi") == 0 || strcmp(t, "audio/mid") == 0 || strcmp(t, "audio/x-midi") == 0 ||
		strcmp(t, "audio/sp-midi") == 0;
	free(t);
	return ok;
}

static void media_error(const char *msg) { rt_throw_new(&javax_microedition_media_MediaException__class, msg); }

jref javax_microedition_media_Manager_createPlayer__Ljava_io_InputStream_2Ljava_lang_String_2(jref in, jref type)
{
	RT_NATIVE_FRAME(F, r, 2, "Manager.createPlayer");
	size_t size = 0;
	uint8_t *data;
	r[0] = in;
	r[1] = type;
	if (rt_nchk(in))
		goto out;
	if (type && !is_midi_type(type)) {
		media_error("unsupported content type");
		goto out;
	}
	data = jio_read_all(in, &size);
	if (!data)
		goto out;
	SmfSong *song = calloc(1, sizeof(*song));
	const char *err = NULL;
	if (!song || smf_parse(data, size, song, &err) != 0) {
		free(song);
		free(data);
		media_error(err ? err : "out of memory");
		goto out;
	}
	free(data);
	media_events_init();
	jref p = rt_new(&media_MidiPlayer__class);
	struct media_MidiPlayer *mp = (struct media_MidiPlayer *)p;
	mp->song = song;
	mp->state = MEDIA_UNREALIZED;
	mp->level = 100;
	mp->passes = 1;
	rt_leave(&F);
	return p;
out:
	rt_leave(&F);
	return NULL;
}
