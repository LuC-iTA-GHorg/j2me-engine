/*
 * seq.c - MIDI sequencer (see seq.h). Event times are converted to sample frames once; rendering advances
 * to the next event, sends it and goes on, so timing does not depend on the size of the audio buffer.
 * After the last pass the synthesizer keeps ringing for the release tails (at most TAIL_SECONDS).
 * The structure (event loop between renders, soft reset at a loop) follows the sequencer of the
 * 7thlevel-engine. Reliability: certain.
 */
#include "seq.h"

#include <stdlib.h>

#define CHUNK 1024      /* frames rendered at a time */
#define TAIL_SECONDS 2

struct Seq {
	const SmfSong *song;
	Synth *synth;
	int rate;
	int64_t *when;      /* frame of each event */
	int64_t end;        /* frame where a pass ends */
	int64_t frame;      /* position in the current pass */
	size_t idx;         /* next event */
	int passes, left;   /* total plays (-1 for ever) and plays still to do after the current one */
	int running;
	int64_t tail;       /* frames of release tail still to render after the last pass */
	float gain;
	float buf[CHUNK * 2];
};

static int64_t us_to_frames(int64_t us, int rate) { return us * rate / 1000000; }

Seq *seq_new(const SmfSong *song, Synth *synth, int rate)
{
	Seq *q = calloc(1, sizeof(*q));
	if (!q)
		return NULL;
	q->when = malloc((song->count ? song->count : 1) * sizeof(int64_t));
	if (!q->when) {
		free(q);
		return NULL;
	}
	q->song = song;
	q->synth = synth;
	q->rate = rate;
	q->passes = q->left = 1;
	q->gain = 1.0f;
	for (size_t i = 0; i < song->count; i++)
		q->when[i] = us_to_frames(song->events[i].time_us, rate);
	q->end = us_to_frames(song->length_us, rate);
	if (song->count && q->when[song->count - 1] > q->end)
		q->end = q->when[song->count - 1];
	return q;
}

void seq_free(Seq *q)
{
	if (!q)
		return;
	synth_free(q->synth);
	free(q->when);
	free(q);
}

void seq_set_passes(Seq *q, int passes) { q->passes = passes; }
void seq_set_gain(Seq *q, float gain) { q->gain = gain < 0 ? 0 : gain > 1 ? 1 : gain; }
int seq_running(const Seq *q) { return q->running; }
int seq_active(const Seq *q) { return q->running || q->tail > 0; }
int64_t seq_position_us(const Seq *q) { return q->frame * 1000000 / q->rate; }

static int at_end(const Seq *q) { return q->idx >= q->song->count && q->frame >= q->end; }

void seq_play(Seq *q)
{
	if (q->running)
		return;
	if (at_end(q) || q->frame == 0) {
		q->frame = 0;
		q->idx = 0;
		q->left = q->passes;
		if (q->synth)
			synth_reset(q->synth);
	}
	q->tail = 0;
	q->running = 1;
}

void seq_pause(Seq *q)
{
	q->running = 0;
	q->tail = 0;
	if (q->synth)
		synth_all_notes_off(q->synth);
}

void seq_seek(Seq *q, int64_t us)
{
	int64_t target = us_to_frames(us < 0 ? 0 : us, q->rate);
	if (target > q->end)
		target = q->end;
	if (q->synth)
		synth_reset(q->synth);
	q->idx = 0;
	while (q->idx < q->song->count && q->when[q->idx] < target) { /* the events at target play from there */
		const SmfEvent *e = &q->song->events[q->idx++];
		if (q->synth && (e->status & 0xF0) != 0x80 && (e->status & 0xF0) != 0x90) /* no notes: only the set-up */
			synth_message(q->synth, e->status, e->d1, e->d2);
	}
	q->frame = target;
	q->left = q->passes;
}

/* The pass is over: starts the next one or stops. Returns SEQ_EOM at the end of the last. */
static int end_of_pass(Seq *q)
{
	if (q->end == 0 || (q->left != -1 && --q->left <= 0)) {
		q->running = 0;
		q->tail = (int64_t)TAIL_SECONDS * q->rate;
		if (q->synth)
			synth_all_notes_off(q->synth);
		return SEQ_EOM;
	}
	q->frame = 0;
	q->idx = 0;
	if (q->synth) {
		synth_all_notes_off(q->synth);
		synth_soft_reset(q->synth);
	}
	return 0;
}

/* Sends the events due at the current frame; returns SEQ_EOM if the last pass ended. */
static int run_due(Seq *q)
{
	int flags = 0;
	while (q->running) {
		while (q->idx < q->song->count && q->when[q->idx] <= q->frame) {
			const SmfEvent *e = &q->song->events[q->idx++];
			if (q->synth)
				synth_message(q->synth, e->status, e->d1, e->d2);
		}
		if (!at_end(q))
			break;
		flags |= end_of_pass(q);
	}
	return flags;
}

/* Frames until something happens (next event, end of the pass), at most max. */
static int until_next(const Seq *q, int max)
{
	int64_t next = q->idx < q->song->count ? q->when[q->idx] : q->end;
	int64_t d = next - q->frame;
	return d < max ? (int)(d > 0 ? d : 1) : max;
}

int seq_render(Seq *q, float *mix, int frames)
{
	int flags = 0;
	for (int done = 0; done < frames && seq_active(q);) {
		flags |= run_due(q);
		int n = frames - done > CHUNK ? CHUNK : frames - done;
		if (q->running)
			n = until_next(q, n);
		else if (q->tail > 0 && n > q->tail)
			n = (int)q->tail;
		if (q->synth) {
			synth_render(q->synth, q->buf, n);
			for (int i = 0; i < n * 2; i++)
				mix[done * 2 + i] += q->buf[i] * q->gain;
		}
		if (q->running)
			q->frame += n;
		else if (q->tail > 0)
			q->tail = (q->synth && synth_voices(q->synth) > 0) ? q->tail - n : 0;
		done += n;
	}
	return flags;
}
