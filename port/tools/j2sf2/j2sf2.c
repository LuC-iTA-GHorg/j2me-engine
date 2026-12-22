/*
 * j2sf2.c - command line of the j2sf2 tool (see j2sf2.h and README.md):
 *   j2sf2 <game.jar> <font.sf2> --out <file.sf2>
 * When the JAR has no MIDI file that plays, or the SoundFont is not one this tool can reduce, the
 * output is the whole SoundFont: larger, never silent. Reliability: certain.
 */
#include "j2sf2.h"
#include "bytes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int write_file(const char *path, const uint8_t *data, size_t size)
{
	FILE *f = fopen(path, "wb");
	int ok = f && fwrite(data, 1, size, f) == size;
	if (f && fclose(f) != 0)
		ok = 0;
	if (!ok)
		fprintf(stderr, "j2sf2: cannot write %s\n", path);
	return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
	if (argc != 5 || strcmp(argv[3], "--out") != 0) {
		fprintf(stderr, "usage: j2sf2 <game.jar> <font.sf2> --out <file.sf2>\n");
		return 2;
	}
	Zip z;
	JarSongs songs;
	size_t size = 0, small_size = 0;
	const char *why = NULL;
	if (zip_open(&z, argv[1]) != 0)
		return 1;
	int rc = jar_songs_read(&z, &songs);
	zip_close(&z);
	uint8_t *font = rc == 0 ? read_file_bytes(argv[2], &size) : NULL;
	if (!font) {
		fprintf(stderr, "j2sf2: cannot read %s\n", rc == 0 ? argv[2] : argv[1]);
		jar_songs_free(&songs);
		return 1;
	}
	uint8_t *small = sf2_reduce(&songs, argv[2], font, size, &small_size, &why);
	if (!small)
		printf("j2sf2: whole SoundFont kept: %s\n", why);
	rc = write_file(argv[4], small ? small : font, small ? small_size : size);
	free(small);
	free(font);
	jar_songs_free(&songs);
	return rc;
}
