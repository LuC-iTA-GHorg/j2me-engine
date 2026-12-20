/*
 * media.h - internals of the MMAPI module (javax.microedition.media): the layout of the player and volume
 * control classes, the registry of playing players, and the delivery of PlayerListener events on the game
 * thread. Source: MMAPI 1.1 (JSR-135). Reliability: certain.
 */
#ifndef J2ME_MEDIA_H
#define J2ME_MEDIA_H

#include "jl.h"
#include "seq.h"

enum { MEDIA_CLOSED = 0, MEDIA_UNREALIZED = 100, MEDIA_REALIZED = 200, MEDIA_PREFETCHED = 300, MEDIA_STARTED = 400 };
enum { MEDIA_MAX_LISTENERS = 4, MEDIA_MAX_ACTIVE = 16, MEDIA_MAX_EVENTS = 32 };
enum { MEDIA_EV_STARTED, MEDIA_EV_STOPPED, MEDIA_EV_END, MEDIA_EV_CLOSED, MEDIA_EV_COUNT };

/* j2me/media/MidiPlayer: a Player for "audio/midi". */
struct media_MidiPlayer {
	struct java_lang_Object super;
	jref listeners[MEDIA_MAX_LISTENERS];
	jref volume;            /* VolumeControl, made on first getControl */
	SmfSong *song;          /* parsed at creation */
	Seq *seq;               /* made by realize/prefetch, with the synthesizer instance */
	jint state;
	jint level;             /* VolumeControl level 0..100 */
	jint muted;
	jint passes;            /* setLoopCount: 1, n, or -1 for ever */
};

/* j2me/media/MidiVolume: the VolumeControl of a player. */
struct media_MidiVolume {
	struct java_lang_Object super;
	jref player;
};

extern RtClass media_MidiPlayer__class, media_MidiVolume__class;
extern RtClass javax_microedition_media_Player__class, javax_microedition_media_PlayerListener__class;
extern RtClass javax_microedition_media_Control__class, javax_microedition_media_control_VolumeControl__class;
extern RtClass javax_microedition_media_MediaException__class;

/* media_font.c: loads the SoundFont on the first call (J2ME_SOUNDFONT or the default places); 1 when loaded. */
int media_load_soundfont(void);

/* media_events.c */
void media_trace(const char *fmt, ...);                  /* stderr line when J2ME_MEDIA_TRACE is set */
void media_events_init(void);                           /* registers the pump and the roots; idempotent */
void media_post_event(jref player, int event);          /* queued, delivered by the pump on the game thread */
void media_set_active(jref player, int active);         /* keeps a playing player alive */
void media_forget(jref player);                         /* drops its queued events (the player is closed) */

/* media_player.c */
float media_gain(const struct media_MidiPlayer *p);
void media_player_sync(struct media_MidiPlayer *p);     /* STARTED -> PREFETCHED when the audio thread ended it */
void media_player_release(struct media_MidiPlayer *p);  /* frees the sequencer and the song */

/* media_manager.c: Player.getControl and getControls (the VolumeControl of the player) */
jref media_player_get_control(jref self, jref name);
jref media_player_get_controls(jref self);

#endif
