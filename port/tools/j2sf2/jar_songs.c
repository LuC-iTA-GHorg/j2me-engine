/*
 * jar_songs.c - the MIDI files of a JAR (see j2sf2.h). Games keep them as entries of their own or packed with other
 * resources in one file, so every entry is searched for the "MThd" of a header chunk. What does not parse is
 * skipped: the player of the engine reads with the same smf.c and would refuse it too. Reliability: certain.
 */
#include "j2sf2.h"

#include <stdlib.h>
#include <string.h>

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* Length of the MIDI file at the start of p: the header and the chunks up to the last track it announces, plus any
 * track that follows (smf.c plays those as well). */
static size_t midi_length(const uint8_t *p, size_t size)
{
	size_t at = 8 + (size_t)be32(p + 4);
	int tracks = p[10] << 8 | p[11];
	while (at < size && size - at >= 8) {
		int is_track = memcmp(p + at, "MTrk", 4) == 0;
		if (!is_track && tracks <= 0)
			break;
		tracks -= is_track;
		at += 8 + (size_t)be32(p + at + 4);
	}
	return at < size ? at : size;
}

static int search(const uint8_t *data, size_t size, JarSongs *out)
{
	for (size_t at = 0; at + 14 <= size; at++) {
		if (memcmp(data + at, "MThd", 4) != 0)
			continue;
		size_t len = midi_length(data + at, size - at);
		SmfSong song;
		if (smf_parse(data + at, len, &song, NULL) != 0)
			continue;
		SmfSong *grown = realloc(out->songs, ((size_t)out->count + 1) * sizeof(SmfSong));
		if (!grown) {
			smf_free(&song);
			return -1;
		}
		out->songs = grown;
		out->songs[out->count++] = song;
		at += len - 1;
	}
	return 0;
}

int jar_songs_read(const Zip *z, JarSongs *out)
{
	memset(out, 0, sizeof *out);
	for (int i = 0; i < z->count; i++) {
		size_t size = 0;
		uint8_t *data = zip_extract(z, i, &size);
		int rc = data ? search(data, size, out) : 0;
		free(data);
		if (rc != 0)
			return -1;
	}
	return 0;
}

void jar_songs_free(JarSongs *s)
{
	for (int i = 0; i < s->count; i++)
		smf_free(&s->songs[i]);
	free(s->songs);
	memset(s, 0, sizeof *s);
}
