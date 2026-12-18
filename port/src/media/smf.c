/*
 * smf.c - Standard MIDI File reader (see smf.h). Tracks are read into one list of raw events (ticks), sorted
 * by tick and then by reading order, and converted to microseconds with the tempo map. Meta events other than
 * tempo and End of Track, and system exclusive messages, are skipped. Format 2 (independent sequences) is
 * played one after the other. Source: "Standard MIDI Files 1.0". Reliability: certain.
 */
#include "smf.h"

#include <stdlib.h>
#include <string.h>

enum { KIND_CHANNEL, KIND_TEMPO, KIND_END };

typedef struct {
	uint64_t tick;
	uint32_t seq;      /* reading order: breaks ties between tracks */
	uint32_t value;    /* tempo in microseconds per quarter note */
	uint8_t kind, status, d1, d2;
} Raw;

typedef struct {
	Raw *raw;
	size_t count, cap;
	uint32_t seq;
	const char *err;
} Reader;

typedef struct {
	const uint8_t *p, *end;
} Cursor;

static int push(Reader *r, Raw ev)
{
	if (r->count == r->cap) {
		size_t cap = r->cap ? r->cap * 2 : 256;
		Raw *grown = realloc(r->raw, cap * sizeof(Raw));
		if (!grown)
			return r->err = "out of memory", -1;
		r->raw = grown;
		r->cap = cap;
	}
	ev.seq = r->seq++;
	r->raw[r->count++] = ev;
	return 0;
}

static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* Variable-length quantity (at most 4 bytes); -1 when the track ends inside it. */
static int64_t read_vlq(Cursor *c)
{
	uint32_t v = 0;
	for (int i = 0; i < 4; i++) {
		if (c->p >= c->end)
			return -1;
		uint8_t b = *c->p++;
		v = v << 7 | (b & 0x7F);
		if (!(b & 0x80))
			return v;
	}
	return -1;
}

/* Number of data bytes of a channel message with this status. */
static int data_bytes(uint8_t status)
{
	return (status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0 ? 1 : 2;
}

/* Meta event (after 0xFF): tempo and End of Track are kept. Returns -1 on a truncated event. */
static int read_meta(Reader *r, Cursor *c, uint64_t tick, int *ended)
{
	if (c->p >= c->end)
		return -1;
	uint8_t type = *c->p++;
	int64_t len = read_vlq(c);
	if (len < 0 || len > c->end - c->p)
		return -1;
	if (type == 0x51 && len == 3) {
		Raw t = {.tick = tick, .kind = KIND_TEMPO, .value = (uint32_t)c->p[0] << 16 | (uint32_t)c->p[1] << 8 | c->p[2]};
		if (t.value && push(r, t) != 0)
			return -1;
	} else if (type == 0x2F) {
		*ended = 1;
	}
	c->p += len;
	return 0;
}

/* One track chunk. Returns the tick of its end, or -1 on a fatal error (r->err set). */
static int64_t read_track(Reader *r, Cursor c, uint64_t base)
{
	uint64_t tick = base;
	uint8_t running = 0;
	int ended = 0;
	while (!ended && c.p < c.end) {
		int64_t delta = read_vlq(&c);
		if (delta < 0 || c.p >= c.end)
			break; /* a truncated track ends where the data ends */
		tick += (uint64_t)delta;
		uint8_t b = *c.p;
		if (b == 0xFF) {
			c.p++;
			if (read_meta(r, &c, tick, &ended) != 0)
				break;
		} else if (b == 0xF0 || b == 0xF7) {
			c.p++;
			int64_t len = read_vlq(&c);
			if (len < 0 || len > c.end - c.p)
				break;
			c.p += len;
		} else {
			if (b & 0x80) {
				running = b;
				c.p++;
			} else if (!running) {
				r->err = "data byte without a status";
				return -1;
			}
			int n = data_bytes(running);
			if (c.end - c.p < n)
				break;
			Raw ev = {.tick = tick, .kind = KIND_CHANNEL, .status = running, .d1 = c.p[0] & 0x7F, .d2 = n == 2 ? c.p[1] & 0x7F : 0};
			c.p += n;
			if (running < 0xF0 && push(r, ev) != 0)
				return -1;
		}
	}
	Raw end = {.tick = tick, .kind = KIND_END};
	return push(r, end) != 0 ? -1 : (int64_t)tick;
}

static int cmp_raw(const void *a, const void *b)
{
	const Raw *x = a, *y = b;
	if (x->tick != y->tick)
		return x->tick < y->tick ? -1 : 1;
	return x->seq < y->seq ? -1 : x->seq > y->seq;
}

/* Microseconds per tick: tempo-based (ticks per quarter note) or fixed (SMPTE). */
typedef struct {
	uint32_t tpq;       /* ticks per quarter note, 0 for SMPTE */
	uint32_t smpte_tps; /* SMPTE: ticks per second */
} Timebase;

static int64_t to_us(const Timebase *tb, uint64_t ticks, uint32_t tempo)
{
	if (!tb->tpq)
		return (int64_t)(ticks * 1000000ull / tb->smpte_tps);
	return (int64_t)(ticks * tempo / tb->tpq);
}

static int build(Reader *r, const Timebase *tb, SmfSong *out)
{
	qsort(r->raw, r->count, sizeof(Raw), cmp_raw);
	out->events = malloc((r->count ? r->count : 1) * sizeof(SmfEvent));
	if (!out->events)
		return r->err = "out of memory", -1;
	uint32_t tempo = 500000;
	uint64_t base_tick = 0;
	int64_t base_us = 0;
	for (size_t i = 0; i < r->count; i++) {
		const Raw *e = &r->raw[i];
		int64_t us = base_us + to_us(tb, e->tick - base_tick, tempo);
		if (e->kind == KIND_TEMPO) {
			base_us = us;
			base_tick = e->tick;
			tempo = e->value;
		} else if (e->kind == KIND_CHANNEL) {
			out->events[out->count++] = (SmfEvent){us, e->status, e->d1, e->d2};
		}
		if (us > out->length_us)
			out->length_us = us;
	}
	return 0;
}

static int read_header(const uint8_t *data, size_t size, Timebase *tb, int *format, int *ntracks, size_t *pos, const char **err)
{
	if (size < 14 || memcmp(data, "MThd", 4) != 0)
		return *err = "not a Standard MIDI File", -1;
	uint32_t hlen = be32(data + 4);
	if (hlen < 6 || hlen > size - 8)
		return *err = "bad header length", -1;
	*format = (int)be16(data + 8);
	*ntracks = (int)be16(data + 10);
	uint32_t div = be16(data + 12);
	if (*format > 2 || div == 0)
		return *err = "unsupported header", -1;
	if (div & 0x8000) {
		uint32_t fps = 256 - (div >> 8), tpf = div & 0xFF;
		if (!tpf || fps < 24 || fps > 30)
			return *err = "bad SMPTE division", -1;
		tb->tpq = 0;
		tb->smpte_tps = fps * tpf;
	} else {
		tb->tpq = div;
	}
	*pos = 8 + hlen;
	return 0;
}

int smf_parse(const uint8_t *data, size_t size, SmfSong *out, const char **err)
{
	const char *dummy;
	Reader r = {0};
	Timebase tb = {0};
	int format, ntracks, rc = -1;
	size_t pos;
	if (!err)
		err = &dummy;
	memset(out, 0, sizeof(*out));
	if (read_header(data, size, &tb, &format, &ntracks, &pos, err) != 0)
		return -1;
	uint64_t base = 0;
	int tracks = 0;
	while (size - pos >= 8) {
		uint32_t len = be32(data + pos + 4);
		int is_track = memcmp(data + pos, "MTrk", 4) == 0;
		size_t avail = size - pos - 8;
		Cursor c = {data + pos + 8, data + pos + 8 + (len < avail ? len : avail)};
		pos += 8 + (len < avail ? len : avail);
		if (!is_track)
			continue;
		int64_t end = read_track(&r, c, format == 2 ? base : 0);
		if (end < 0)
			goto done;
		if (format == 2)
			base = (uint64_t)end;
		tracks++;
	}
	if (tracks == 0) {
		r.err = "no track";
		goto done;
	}
	rc = build(&r, &tb, out);
done:
	if (rc != 0) {
		*err = r.err ? r.err : "bad file";
		smf_free(out);
	}
	free(r.raw);
	return rc;
}

void smf_free(SmfSong *song)
{
	free(song->events);
	memset(song, 0, sizeof(*song));
}
