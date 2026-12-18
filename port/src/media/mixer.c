/*
 * mixer.c - mixer of running sequencers (see mixer.h). The slot table and the end-of-media queue are
 * guarded by the audio lock. Reliability: certain.
 */
#include "mixer.h"
#include "audio.h"

#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

typedef struct {
	Seq *q;
	void *owner;
} Slot;

static Slot slots[MIXER_MAX];
static int nslots;
static void *eom_queue[MIXER_MAX];
static int neom;
static int device_tried, device_ok;

/* wall-clock rendering without a device */
static int64_t clock_start_ms, clock_frames;
static float scratch[1024 * 2];

static int64_t wall_ms(void)
{
#ifdef _WIN32
	/* 100 ns ticks since 1601 -> ms since 1970; MinGW's time.h has no TIME_UTC for timespec_get */
	FILETIME ft;
	GetSystemTimeAsFileTime(&ft);
	uint64_t ticks = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
	return (int64_t)(ticks / 10000 - 11644473600000ULL);
#else
	struct timespec ts;
	timespec_get(&ts, TIME_UTC);
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#endif
}

void mixer_lock(void) { audio_lock(); }
void mixer_unlock(void) { audio_unlock(); }

static void push_eom(void *owner)
{
	if (neom < MIXER_MAX)
		eom_queue[neom++] = owner;
}

void mixer_render(float *out, int frames)
{
	memset(out, 0, (size_t)frames * 2 * sizeof(float));
	for (int i = 0; i < nslots; i++)
		if (seq_render(slots[i].q, out, frames) & SEQ_EOM)
			push_eom(slots[i].owner);
	int kept = 0;
	for (int i = 0; i < nslots; i++)
		if (seq_active(slots[i].q))
			slots[kept++] = slots[i];
	nslots = kept;
	for (int i = 0; i < frames * 2; i++)
		out[i] = out[i] > 1.0f ? 1.0f : out[i] < -1.0f ? -1.0f : out[i];
}

static void device_render(float *out, int frames) { mixer_render(out, frames); }

int mixer_open_device(void)
{
	if (!device_tried) {
		device_tried = 1;
		device_ok = audio_open(device_render);
	}
	return device_ok;
}

void mixer_shutdown(void)
{
	audio_close();
	device_ok = 0;
	device_tried = 0;
	nslots = neom = 0;
}

int mixer_add(Seq *q, void *owner)
{
	for (int i = 0; i < nslots; i++)
		if (slots[i].q == q)
			return 0;
	if (nslots == MIXER_MAX)
		return -1;
	if (nslots == 0)
		clock_start_ms = 0; /* the wall clock starts when the first player does */
	slots[nslots++] = (Slot){q, owner};
	return 0;
}

void mixer_remove(Seq *q, void *owner)
{
	int kept = 0;
	for (int i = 0; i < nslots; i++)
		if (slots[i].q != q)
			slots[kept++] = slots[i];
	nslots = kept;
	kept = 0;
	for (int i = 0; i < neom; i++)
		if (eom_queue[i] != owner)
			eom_queue[kept++] = eom_queue[i];
	neom = kept;
}

void *mixer_pop_eom(void)
{
	void *owner = NULL;
	mixer_lock();
	if (neom > 0) {
		owner = eom_queue[0];
		memmove(eom_queue, eom_queue + 1, (size_t)(--neom) * sizeof(void *));
	}
	mixer_unlock();
	return owner;
}

void mixer_pump(void)
{
	if (device_ok || nslots == 0)
		return;
	int64_t now = wall_ms();
	if (!clock_start_ms) {
		clock_start_ms = now;
		clock_frames = 0;
	}
	int64_t due = (now - clock_start_ms) * AUDIO_RATE / 1000 - clock_frames;
	while (due > 0) {
		int n = due > 1024 ? 1024 : (int)due;
		mixer_render(scratch, n);
		clock_frames += n;
		due -= n;
	}
}
