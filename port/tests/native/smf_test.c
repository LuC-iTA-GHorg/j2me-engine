/*
 * smf_test.c - tests of the Standard MIDI File reader on files built in memory: timing with a tempo map,
 * running status, two tracks merged, SMPTE division, format 2, truncated and invalid files.
 */
#include "check.h"
#include "smf_builder.h"
#include "smf.h"

#include <stdlib.h>

static SmfBuilder b;

static void test_basic_timing(void)
{
	SmfSong s;
	const char *err = NULL;
	sb_begin(&b, 0, 1, 480);
	sb_track(&b);
	sb_event3(&b, 0, 0x90, 60, 100);
	sb_event3(&b, 480, 0x80, 60, 0); /* a quarter note at 120 bpm = 500 ms */
	sb_end_track(&b, 480);
	CHECK_EQ(smf_parse(b.data, b.len, &s, &err), 0);
	CHECK_EQ(s.count, 2);
	CHECK_EQ(s.events[0].time_us, 0);
	CHECK_EQ(s.events[1].time_us, 500000);
	CHECK_EQ(s.events[1].status, 0x80);
	CHECK_EQ(s.length_us, 1000000);
	smf_free(&s);
}

static void test_tempo_change(void)
{
	SmfSong s;
	sb_begin(&b, 0, 1, 480);
	sb_track(&b);
	sb_event3(&b, 0, 0x90, 60, 100);
	sb_tempo(&b, 480, 1000000); /* 60 bpm from the second beat */
	sb_event3(&b, 480, 0x80, 60, 0);
	sb_end_track(&b, 0);
	CHECK_EQ(smf_parse(b.data, b.len, &s, NULL), 0);
	CHECK_EQ(s.events[1].time_us, 500000 + 1000000);
	CHECK_EQ(s.length_us, 1500000);
	smf_free(&s);
}

static void test_running_status_and_program_change(void)
{
	SmfSong s;
	sb_begin(&b, 0, 1, 96);
	sb_track(&b);
	sb_vlq(&b, 0);
	sb_put(&b, "\xC3\x05", 2);       /* program change on channel 3: one data byte */
	sb_vlq(&b, 0);
	sb_put(&b, "\x92\x40\x50", 3);   /* note on, channel 2 */
	sb_vlq(&b, 96);
	sb_put(&b, "\x41\x50", 2);       /* running status: another note on, channel 2 */
	sb_end_track(&b, 0);
	CHECK_EQ(smf_parse(b.data, b.len, &s, NULL), 0);
	CHECK_EQ(s.count, 3);
	CHECK_EQ(s.events[0].status, 0xC3);
	CHECK_EQ(s.events[0].d1, 5);
	CHECK_EQ(s.events[2].status, 0x92);
	CHECK_EQ(s.events[2].d1, 0x41);
	CHECK_EQ(s.events[2].time_us, 500000);
	smf_free(&s);
}

static void test_two_tracks_merge(void)
{
	SmfSong s;
	sb_begin(&b, 1, 2, 480);
	sb_track(&b);
	sb_event3(&b, 0, 0x90, 60, 100);
	sb_event3(&b, 960, 0x80, 60, 0);
	sb_end_track(&b, 0);
	sb_track(&b);
	sb_event3(&b, 480, 0x91, 64, 100);
	sb_end_track(&b, 0);
	CHECK_EQ(smf_parse(b.data, b.len, &s, NULL), 0);
	CHECK_EQ(s.count, 3);
	CHECK_EQ(s.events[1].status, 0x91); /* the second track's event falls between the first track's */
	CHECK_EQ(s.events[1].time_us, 500000);
	CHECK_EQ(s.events[2].time_us, 1000000);
	smf_free(&s);
}

static void test_smpte(void)
{
	SmfSong s;
	sb_begin(&b, 0, 1, 0xE728); /* -25 frames per second, 40 ticks per frame = 1000 ticks per second */
	sb_track(&b);
	sb_event3(&b, 500, 0x90, 60, 100);
	sb_end_track(&b, 500);
	CHECK_EQ(smf_parse(b.data, b.len, &s, NULL), 0);
	CHECK_EQ(s.events[0].time_us, 500000);
	CHECK_EQ(s.length_us, 1000000);
	smf_free(&s);
}

static void test_format2_in_sequence(void)
{
	SmfSong s;
	sb_begin(&b, 2, 2, 480);
	sb_track(&b);
	sb_event3(&b, 0, 0x90, 60, 100);
	sb_end_track(&b, 480);
	sb_track(&b);
	sb_event3(&b, 0, 0x90, 62, 100);
	sb_end_track(&b, 480);
	CHECK_EQ(smf_parse(b.data, b.len, &s, NULL), 0);
	CHECK_EQ(s.count, 2);
	CHECK_EQ(s.events[1].time_us, 500000); /* the second sequence starts where the first ended */
	CHECK_EQ(s.length_us, 1000000);
	smf_free(&s);
}

static void test_bad_files(void)
{
	SmfSong s;
	const char *err = NULL;
	CHECK(smf_parse((const uint8_t *)"RIFF0000WAVEfmt ", 16, &s, &err) != 0);
	CHECK(err != NULL);
	CHECK(smf_parse((const uint8_t *)"MThd", 4, &s, &err) != 0);
	sb_begin(&b, 0, 1, 480);
	CHECK(smf_parse(b.data, b.len, &s, &err) != 0); /* a header and no track */
	sb_begin(&b, 0, 1, 0);
	sb_track(&b);
	sb_end_track(&b, 0);
	CHECK(smf_parse(b.data, b.len, &s, &err) != 0); /* division 0 */
	sb_begin(&b, 0, 1, 480);
	sb_track(&b);
	sb_event3(&b, 0, 0x90, 60, 100);
	sb_event3(&b, 480, 0x80, 60, 0);
	sb_end_track(&b, 0);
	CHECK_EQ(smf_parse(b.data, b.len - 2, &s, &err), 0); /* cut inside End of Track: both notes play */
	CHECK_EQ(s.count, 2);
	smf_free(&s);
	CHECK_EQ(smf_parse(b.data, b.len - 6, &s, &err), 0); /* cut inside the note off: only the first */
	CHECK_EQ(s.count, 1);
	smf_free(&s);
}

int main(void)
{
	test_basic_timing();
	test_tempo_change();
	test_running_status_and_program_change();
	test_two_tracks_merge();
	test_smpte();
	test_format2_in_sequence();
	test_bad_files();
	return checks_report("smf_test");
}
