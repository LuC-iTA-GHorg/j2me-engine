/*
 * smf.h - Standard MIDI File reader: turns a file (format 0, 1 or 2) into one list of timed channel messages.
 * The tempo map is applied while reading, so every event carries its time in microseconds and the
 * sequencer never has to know about ticks. Source: "Standard MIDI Files 1.0" (MIDI Manufacturers Association).
 * Reliability: certain.
 */
#ifndef J2ME_SMF_H
#define J2ME_SMF_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
	int64_t time_us;       /* from the start of the song */
	uint8_t status;        /* 0x80..0xEF: message and channel */
	uint8_t d1, d2;        /* data bytes (d2 is 0 for program change and channel pressure) */
} SmfEvent;

typedef struct {
	SmfEvent *events;      /* sorted by time, then by track, then by position in the track */
	size_t count;
	int64_t length_us;     /* end of the longest track (its End of Track), at least the last event */
} SmfSong;

/* Parses data[0..size). Returns 0 on success, otherwise -1 and a message in err (may be NULL). */
int smf_parse(const uint8_t *data, size_t size, SmfSong *out, const char **err);
void smf_free(SmfSong *song);

#endif
