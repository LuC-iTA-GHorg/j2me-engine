/*
 * midirender.c - renders a Standard MIDI File to a 16-bit stereo WAV with the same sequencer, synthesizer and
 * mixer the player uses, without audio hardware and faster than real time. For listening tests and for
 * checking the music against another player.
 *   midirender <in.mid> <out.wav> [--seconds N] [--passes N] [--level 0..100] [--soundfont FILE]
 * Without --seconds it renders up to the end of media plus the release tail. The SoundFont comes from
 * --soundfont, else the J2ME_SOUNDFONT environment variable. Prints the length, the peak and the RMS level.
 */
#include "mixer.h"
#include "audio.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOCK 1024

static void put16(FILE *f, unsigned v) { fputc(v & 255, f), fputc(v >> 8 & 255, f); }
static void put32(FILE *f, unsigned v) { put16(f, v & 0xFFFF), put16(f, v >> 16); }

static void wav_header(FILE *f, unsigned frames)
{
	fwrite("RIFF", 1, 4, f);
	put32(f, 36 + frames * 4);
	fwrite("WAVEfmt ", 1, 8, f);
	put32(f, 16);
	put16(f, 1);
	put16(f, 2);
	put32(f, AUDIO_RATE);
	put32(f, AUDIO_RATE * 4);
	put16(f, 4);
	put16(f, 16);
	fwrite("data", 1, 4, f);
	put32(f, frames * 4);
}

static uint8_t *read_file(const char *path, size_t *size)
{
	FILE *f = fopen(path, "rb");
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	*size = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t *buf = malloc(*size + 1);
	if (buf && fread(buf, 1, *size, f) != *size) {
		free(buf);
		buf = NULL;
	}
	fclose(f);
	return buf;
}

typedef struct {
	const char *in, *out, *font;
	double seconds;
	int passes, level;
} Options;

static int parse_options(int argc, char **argv, Options *o)
{
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--seconds") && i + 1 < argc)
			o->seconds = atof(argv[++i]);
		else if (!strcmp(argv[i], "--passes") && i + 1 < argc)
			o->passes = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--level") && i + 1 < argc)
			o->level = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--soundfont") && i + 1 < argc)
			o->font = argv[++i];
		else if (!o->in)
			o->in = argv[i];
		else if (!o->out)
			o->out = argv[i];
	}
	if (o->in && o->out)
		return 0;
	fputs("usage: midirender <in.mid> <out.wav> [--seconds N] [--passes N] [--level 0..100] [--soundfont FILE]\n", stderr);
	return -1;
}

/* Renders the playing sequencer into f; returns the frames written and sets the end-of-media frame and levels. */
static unsigned render(Seq *q, FILE *f, double seconds, long *eom_frame, double *peak, double *rms)
{
	unsigned frames = 0, limit = seconds > 0 ? (unsigned)(seconds * AUDIO_RATE) : ~0u;
	double sum = 0;
	float buf[BLOCK * 2];
	*eom_frame = -1;
	*peak = 0;
	while (frames < limit && (seconds > 0 || seq_active(q))) {
		mixer_render(buf, BLOCK);
		if (mixer_pop_eom() && *eom_frame < 0)
			*eom_frame = frames + BLOCK;
		for (int i = 0; i < BLOCK * 2; i++) {
			put16(f, (unsigned)(int16_t)lrintf(buf[i] * 32767.0f) & 0xFFFF);
			sum += (double)buf[i] * buf[i];
			*peak = fmax(*peak, fabs(buf[i]));
		}
		frames += BLOCK;
	}
	*rms = sqrt(sum / (frames * 2.0 + 1));
	return frames;
}

int main(int argc, char **argv)
{
	Options o = {.font = getenv("J2ME_SOUNDFONT"), .passes = 1, .level = 100};
	if (parse_options(argc, argv, &o) != 0)
		return 2;
	size_t size;
	uint8_t *data = read_file(o.in, &size);
	SmfSong song;
	const char *err = NULL;
	if (!data || smf_parse(data, size, &song, &err) != 0) {
		fprintf(stderr, "midirender: cannot read %s: %s\n", o.in, err ? err : "file");
		return 1;
	}
	if (!o.font || !synth_load_font(o.font))
		fputs("midirender: no SoundFont loaded, the output is silent\n", stderr);
	Seq *q = seq_new(&song, synth_new(AUDIO_RATE), AUDIO_RATE);
	seq_set_passes(q, o.passes);
	seq_set_gain(q, (float)o.level / 100.0f);
	seq_play(q);
	mixer_add(q, q);
	FILE *f = fopen(o.out, "wb");
	if (!f)
		return 1;
	wav_header(f, 0);
	long eom_frame;
	double peak, rms;
	unsigned frames = render(q, f, o.seconds, &eom_frame, &peak, &rms);
	fseek(f, 0, SEEK_SET);
	wav_header(f, frames);
	fclose(f);
	printf("rendered %.2f s, song %.2f s, end of media at %.2f s, peak %.3f, rms %.4f\n", (double)frames / AUDIO_RATE,
		(double)song.length_us / 1e6, eom_frame < 0 ? -1.0 : (double)eom_frame / AUDIO_RATE, peak, rms);
	seq_free(q);
	smf_free(&song);
	free(data);
	return 0;
}
