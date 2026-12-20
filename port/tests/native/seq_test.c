/*
 * seq_test.c - tests of the sequencer and the mixer (silent timing, a counting synthesizer: fake_synth.c): end of media
 * at the right frame, passes, forever, pause and resume, seek, notes at the seek point, an empty song, the mixer queue.
 */
#include "check.h"
#include "smf_builder.h"
#include "mixer.h"
#include "fake_synth.h"

#define RATE 44100
#define BLOCK 1024

static SmfBuilder b;
static SmfSong song;

/* One note, one second long (120 bpm, 480 ticks per quarter: the track ends at tick 960). */
static void make_song(void)
{
	sb_begin(&b, 0, 1, 480);
	sb_track(&b);
	sb_event3(&b, 0, 0x90, 60, 100);
	sb_event3(&b, 480, 0x80, 60, 0);
	sb_end_track(&b, 480);
	CHECK_EQ(smf_parse(b.data, b.len, &song, NULL), 0);
}

/* Renders until the end of media or max_frames; returns the frame count at which SEQ_EOM was seen, or -1. */
static long run_until_eom(Seq *q, long max_frames)
{
	float buf[BLOCK * 2];
	long frames = 0;
	while (seq_active(q) && frames < max_frames) {
		for (int i = 0; i < BLOCK * 2; i++)
			buf[i] = 0;
		int flags = seq_render(q, buf, BLOCK);
		frames += BLOCK;
		if (flags & SEQ_EOM)
			return frames;
	}
	return -1;
}

static void test_single_pass(void)
{
	Seq *q = seq_new(&song, NULL, RATE);
	CHECK(!seq_running(q));
	seq_play(q);
	CHECK(seq_running(q));
	long at = run_until_eom(q, RATE * 10);
	CHECK(at >= RATE && at <= RATE + BLOCK);
	CHECK(!seq_running(q));
	CHECK_EQ(seq_position_us(q), 1000000);
	seq_free(q);
}

static void test_passes(void)
{
	Seq *q = seq_new(&song, NULL, RATE);
	seq_set_passes(q, 3);
	seq_play(q);
	long at = run_until_eom(q, RATE * 10);
	CHECK(at >= 3 * RATE && at <= 3 * RATE + BLOCK);
	seq_play(q); /* after the end it plays again from the start, three passes again */
	at = run_until_eom(q, RATE * 10);
	CHECK(at >= 3 * RATE && at <= 3 * RATE + BLOCK);
	seq_free(q);
}

static void test_forever_then_pause(void)
{
	Seq *q = seq_new(&song, NULL, RATE);
	seq_set_passes(q, -1);
	seq_play(q);
	CHECK_EQ(run_until_eom(q, RATE * 5), -1); /* five passes and no end */
	CHECK(seq_running(q));
	seq_pause(q);
	CHECK(!seq_running(q));
	seq_free(q);
}

static void test_pause_resume(void)
{
	Seq *q = seq_new(&song, NULL, RATE);
	float buf[BLOCK * 2] = {0};
	seq_play(q);
	for (int i = 0; i < 10; i++)
		seq_render(q, buf, BLOCK);
	seq_pause(q);
	int64_t held = seq_position_us(q);
	CHECK(held > 200000 && held < 260000);
	CHECK_EQ(seq_render(q, buf, BLOCK), 0);
	CHECK_EQ(seq_position_us(q), held);
	seq_play(q); /* resumes where it stopped: the rest of the second */
	long at = run_until_eom(q, RATE * 5);
	long left = (long)((1000000 - held) * RATE / 1000000);
	CHECK(at >= left && at <= left + BLOCK);
	seq_free(q);
}

static void test_seek(void)
{
	Seq *q = seq_new(&song, NULL, RATE);
	seq_seek(q, 400000);
	CHECK_EQ(seq_position_us(q), 400000);
	seq_play(q);
	long at = run_until_eom(q, RATE * 5);
	long left = (long)(600000LL * RATE / 1000000);
	CHECK(at >= left && at <= left + BLOCK);
	seq_seek(q, 9000000); /* beyond the end: clamped */
	CHECK_EQ(seq_position_us(q), 1000000);
	seq_free(q);
}

/* MMAPI setMediaTime(t) then start(): the notes that begin exactly at t are played (two notes, at 0 and 0.5 s). */
static void test_seek_to_a_note(void)
{
	SmfSong two;
	SmfBuilder t;
	sb_begin(&t, 0, 1, 480);
	sb_track(&t);
	sb_event3(&t, 0, 0x90, 60, 100);
	sb_event3(&t, 240, 0x80, 60, 0);
	sb_event3(&t, 240, 0x90, 64, 100);
	sb_event3(&t, 240, 0x80, 64, 0);
	sb_end_track(&t, 240);
	CHECK_EQ(smf_parse(t.data, t.len, &two, NULL), 0);
	Synth *s = synth_new(RATE);
	Seq *q = seq_new(&two, s, RATE);
	seq_seek(q, 500000);
	seq_play(q);
	CHECK(run_until_eom(q, RATE * 5) >= 0);
	CHECK_EQ(fake_synth_note_ons(s), 1);
	seq_free(q);
	smf_free(&two);
}

static void test_empty_song(void)
{
	SmfSong empty;
	SmfBuilder e;
	sb_begin(&e, 0, 1, 480);
	sb_track(&e);
	sb_end_track(&e, 0);
	CHECK_EQ(smf_parse(e.data, e.len, &empty, NULL), 0);
	Seq *q = seq_new(&empty, NULL, RATE);
	seq_set_passes(q, -1);
	seq_play(q);
	CHECK(run_until_eom(q, RATE) >= 0); /* an empty song ends at once even when it loops for ever */
	seq_free(q);
	smf_free(&empty);
}

static void test_mixer_queue(void)
{
	static int owner_a, owner_b;
	Seq *a = seq_new(&song, NULL, RATE), *c = seq_new(&song, NULL, RATE);
	float out[BLOCK * 2];
	seq_set_passes(c, 2);
	seq_play(a);
	seq_play(c);
	mixer_lock();
	CHECK_EQ(mixer_add(a, &owner_a), 0);
	CHECK_EQ(mixer_add(c, &owner_b), 0);
	CHECK_EQ(mixer_add(a, &owner_a), 0); /* adding twice is harmless */
	mixer_unlock();
	void *first = NULL, *second = NULL;
	for (int i = 0; i < 3 * RATE / BLOCK + 4; i++) {
		mixer_render(out, BLOCK);
		void *o;
		while ((o = mixer_pop_eom()) != NULL)
			if (!first)
				first = o;
			else
				second = o;
	}
	CHECK(first == &owner_a); /* the one-pass player ends first, the two-pass player after it */
	CHECK(second == &owner_b);
	CHECK(mixer_pop_eom() == NULL);
	seq_free(a);
	seq_free(c);
}

int main(void)
{
	make_song();
	test_single_pass();
	test_passes();
	test_forever_then_pause();
	test_pause_resume();
	test_seek();
	test_seek_to_a_note();
	test_empty_song();
	test_mixer_queue();
	smf_free(&song);
	return checks_report("seq_test");
}
