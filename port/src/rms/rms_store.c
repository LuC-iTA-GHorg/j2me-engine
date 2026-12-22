/*
 * rms_store.c - an in-memory record store: records with increasing ids (never reused, as in MIDP),
 * size limit, version and modification time. Persistence is rms_file.c. Reliability: certain.
 */
#include "rms.h"
#include "rt_clock.h"

#include <stdlib.h>
#include <string.h>

RmsStore *rms_store_new(const char *name)
{
	RmsStore *s = calloc(1, sizeof(*s));
	if (!s)
		return NULL;
	s->name = malloc(strlen(name) + 1);
	if (!s->name) {
		free(s);
		return NULL;
	}
	strcpy(s->name, name);
	s->next_id = 1;
	s->modified_ms = rt_time_millis();
	return s;
}

void rms_store_free(RmsStore *s)
{
	if (!s)
		return;
	for (size_t i = 0; i < s->count; i++)
		free(s->recs[i].data);
	free(s->recs);
	free(s->name);
	free(s);
}

static void touch(RmsStore *s)
{
	s->version++;
	s->modified_ms = rt_time_millis();
}

static uint8_t *copy_bytes(const uint8_t *data, uint32_t len)
{
	if (len == 0)
		return NULL;
	uint8_t *p = malloc(len);
	if (p)
		memcpy(p, data, len);
	return p;
}

int32_t rms_store_add(RmsStore *s, const uint8_t *data, uint32_t len)
{
	if (len > RMS_MAX_BYTES || s->bytes + len > RMS_MAX_BYTES)
		return -2;
	if (s->count == s->cap) {
		size_t cap = s->cap ? s->cap * 2 : 4;
		RmsRecord *grown = realloc(s->recs, cap * sizeof(RmsRecord));
		if (!grown)
			return -1;
		s->recs = grown;
		s->cap = cap;
	}
	uint8_t *copy = copy_bytes(data, len);
	if (len && !copy)
		return -1;
	RmsRecord *r = &s->recs[s->count++];
	r->id = s->next_id++;
	r->len = len;
	r->data = copy;
	s->bytes += len;
	touch(s);
	return r->id;
}

RmsRecord *rms_store_find(RmsStore *s, int32_t id)
{
	size_t lo = 0, hi = s->count;
	while (lo < hi) {
		size_t mid = (lo + hi) / 2;
		if (s->recs[mid].id < id)
			lo = mid + 1;
		else
			hi = mid;
	}
	return lo < s->count && s->recs[lo].id == id ? &s->recs[lo] : NULL;
}

int rms_store_set(RmsStore *s, int32_t id, const uint8_t *data, uint32_t len)
{
	RmsRecord *r = rms_store_find(s, id);
	if (!r)
		return -3;
	if (len > RMS_MAX_BYTES || s->bytes - r->len + len > RMS_MAX_BYTES)
		return -2;
	uint8_t *copy = copy_bytes(data, len);
	if (len && !copy)
		return -1;
	free(r->data);
	s->bytes = s->bytes - r->len + len;
	r->data = copy;
	r->len = len;
	touch(s);
	return 0;
}

int rms_store_delete(RmsStore *s, int32_t id)
{
	RmsRecord *r = rms_store_find(s, id);
	if (!r)
		return -3;
	s->bytes -= r->len;
	free(r->data);
	memmove(r, r + 1, (size_t)(s->recs + s->count - (r + 1)) * sizeof(RmsRecord));
	s->count--;
	touch(s);
	return 0;
}
