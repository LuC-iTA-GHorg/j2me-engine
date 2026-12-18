/*
 * media_events.c - PlayerListener events. The audio thread only marks the end of a sequence (mixer.c); here
 * the game thread, at every Thread.sleep / Thread.yield (rt_add_sleep_pump), turns those marks and the
 * started / stopped / closed notifications into playerUpdate(player, event, data) calls, so a listener
 * runs on the game thread exactly as MIDP callbacks do and may call player.start() or close() freely.
 * The event names are interned strings: a game that compares them with == (as with "endOfMedia") works.
 * The event data is null (MMAPI passes a Long with the media time, and this runtime has no Long).
 * Source: MMAPI 1.1, PlayerListener. Reliability: certain.
 */
#include "media.h"
#include "mixer.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const event_text[MEDIA_EV_COUNT] = {"started", "stopped", "endOfMedia", "closed"};

static jref names[MEDIA_EV_COUNT];       /* interned event strings */
static jref active[MEDIA_MAX_ACTIVE];    /* players that are playing: kept alive for their end of media */
static jref queued[MEDIA_MAX_EVENTS];    /* players of the queued events */
static uint8_t queued_kind[MEDIA_MAX_EVENTS];
static int nqueued, delivering, inited;

void media_trace(const char *fmt, ...)
{
	static int enabled = -1;
	if (enabled < 0)
		enabled = getenv("J2ME_MEDIA_TRACE") != NULL;
	if (!enabled)
		return;
	va_list ap;
	va_start(ap, fmt);
	fputs("media: ", stderr);
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
	va_end(ap);
}

#define PLAYER(o) ((struct media_MidiPlayer *)(o))

static void dispatch(jref player, int kind)
{
	static const char *const desc = "(Ljavax/microedition/media/Player;Ljava/lang/String;Ljava/lang/Object;)V";
	RT_NATIVE_FRAME(F, r, 3, "media_dispatch");
	r[0] = player;
	r[1] = names[kind];
	for (int i = 0; i < MEDIA_MAX_LISTENERS; i++) {
		r[2] = PLAYER(player)->listeners[i];
		if (!r[2])
			continue;
		RtFn fn = rt_find_method(r[2]->cls, "playerUpdate", desc);
		if (!fn)
			continue;
		((void (*)(jref, jref, jref, jref))fn)(r[2], r[0], r[1], NULL);
		if (rt_exc)
			rt_report_uncaught("PlayerListener.playerUpdate");
	}
	rt_leave(&F);
}

static void deliver_queued(void)
{
	while (nqueued > 0) {
		jref player = queued[0];
		int kind = queued_kind[0];
		memmove(queued, queued + 1, (size_t)(nqueued - 1) * sizeof(jref));
		memmove(queued_kind, queued_kind + 1, (size_t)(nqueued - 1));
		queued[--nqueued] = NULL;
		dispatch(player, kind);
	}
}

/* Game thread, every sleep. */
static void media_pump(void)
{
	mixer_pump();
	void *owner;
	while ((owner = mixer_pop_eom()) != NULL)
		media_player_sync(PLAYER((jref)owner));
	if (delivering || nqueued == 0)
		return;
	delivering = 1;
	deliver_queued();
	delivering = 0;
}

static void media_exit(void)
{
	mixer_shutdown();
}

void media_events_init(void)
{
	if (inited)
		return;
	inited = 1;
	rt_root_range(names, MEDIA_EV_COUNT);
	rt_root_range(active, MEDIA_MAX_ACTIVE);
	rt_root_range(queued, MEDIA_MAX_EVENTS);
	for (int i = 0; i < MEDIA_EV_COUNT; i++)
		names[i] = rt_intern(rt_string_from_utf8(event_text[i]));
	rt_add_sleep_pump(media_pump);
	atexit(media_exit);
}

void media_post_event(jref player, int event)
{
	media_trace("%s (player %p)", event_text[event], (void *)player);
	if (nqueued == MEDIA_MAX_EVENTS) { /* nobody is listening in time: the oldest report goes */
		memmove(queued, queued + 1, (MEDIA_MAX_EVENTS - 1) * sizeof(jref));
		memmove(queued_kind, queued_kind + 1, MEDIA_MAX_EVENTS - 1);
		nqueued--;
	}
	queued[nqueued] = player;
	queued_kind[nqueued++] = (uint8_t)event;
}

void media_set_active(jref player, int on)
{
	int free_slot = -1;
	for (int i = 0; i < MEDIA_MAX_ACTIVE; i++) {
		if (active[i] == player) {
			if (!on)
				active[i] = NULL;
			return;
		}
		if (!active[i] && free_slot < 0)
			free_slot = i;
	}
	if (on && free_slot >= 0)
		active[free_slot] = player;
}

void media_forget(jref player)
{
	int kept = 0;
	for (int i = 0; i < nqueued; i++)
		if (queued[i] != player) {
			queued[kept] = queued[i];
			queued_kind[kept++] = queued_kind[i];
		}
	for (int i = kept; i < nqueued; i++)
		queued[i] = NULL;
	nqueued = kept;
	media_set_active(player, 0);
}
