/*
 * j2sf2.h - the j2sf2 tool: a copy of the SoundFont with only the samples that the music of one JAR plays.
 * The result depends on the music of the game: it stays in the build folder and is never committed.
 */
#ifndef J2SF2_H
#define J2SF2_H

#include "smf.h"
#include "tsf.h"
#include "zip.h"

/* ---- jar_songs.c */

typedef struct {
	SmfSong *songs;
	int count;
} JarSongs;

/* Every MIDI file found inside the entries of the JAR, also in the middle of one. 0, or -1 (out of memory). */
int jar_songs_read(const Zip *z, JarSongs *out);
void jar_songs_free(JarSongs *s);

/* ---- sf2_file.c */

typedef struct {
	const uint8_t *data;       /* the whole .sf2 */
	size_t size;
	size_t sdta, sdta_size;    /* the LIST chunk of the samples, header included */
	size_t smpl, frames;       /* 16-bit samples: offset of the first and how many */
	size_t shdr;               /* sample headers: offset of the first */
	int nsamples;              /* without the terminal record */
	uint8_t *used;             /* one flag per sample header */
} Sf2;

/* Finds the chunks. 0, or -1 when the file is not a SoundFont 2 file or memory runs out. */
int sf2_open(Sf2 *sf, const uint8_t *data, size_t size);
void sf2_close(Sf2 *sf);
/* Marks the samples that hold frame `first`; the voice reads up to `last`. -1 when no sample covers the range or its
 * header is not one this tool can move (compressed or damaged). */
int sf2_use(Sf2 *sf, uint32_t first, uint32_t last);
int sf2_used_count(const Sf2 *sf);
/* The file without the unused samples (malloc'd, *size bytes); NULL if memory runs out. */
uint8_t *sf2_reduced(const Sf2 *sf, size_t *size);

/* ---- sf2_reduce.c */

/* The SoundFont font[0..size), also in the file font_path, with only the samples the songs play (malloc'd, *out_size
 * bytes), or NULL with the reason in *why. */
uint8_t *sf2_reduce(const JarSongs *songs, const char *font_path, const uint8_t *font, size_t size, size_t *out_size, const char **why);

/* ---- tsf_voices.c */

/* Takes one sounding voice out of f and gives the frames it reads. 0 when no voice is left. */
int tsf_take_voice(tsf *f, uint32_t *first, uint32_t *last);

#endif
