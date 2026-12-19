/*
 * rms_file.c - the file of a record store. All integers little-endian:
 *   "J2RS", u32 format (1), u32 version, u32 next id, u32 record count, i64 modified (ms since 1970),
 *   u32 name length + name (UTF-8), then per record u32 id, u32 length, data; last u32: CRC-32 of all before.
 * Saving is atomic: the whole file is written to "<path>.<process id>.tmp", flushed to disk and renamed over <path>, so a
 * crash leaves the old file or the new one, never half of each; two processes never share a temporary file. Only a
 * file whose content fails the checks is "damaged" (-1); one that cannot be opened or read now is -2.
 * Reliability: certain (own format).
 */
#include "rms.h"

#include <stdlib.h>
#include <string.h>

#define FORMAT 1
#define MAX_FILE (RMS_MAX_BYTES + (1u << 20))

static uint32_t crc32(const uint8_t *p, size_t n)
{
	uint32_t crc = 0xFFFFFFFFu;
	for (size_t i = 0; i < n; i++) {
		crc ^= p[i];
		for (int k = 0; k < 8; k++)
			crc = crc >> 1 ^ (0xEDB88320u & (0u - (crc & 1)));
	}
	return ~crc;
}

static void put32(uint8_t **p, uint32_t v)
{
	for (int i = 0; i < 4; i++)
		*(*p)++ = (uint8_t)(v >> (8 * i));
}

static void put64(uint8_t **p, uint64_t v)
{
	put32(p, (uint32_t)v);
	put32(p, (uint32_t)(v >> 32));
}

static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

int rms_file_save(const RmsStore *s, const char *path)
{
	size_t name_len = strlen(s->name);
	size_t size = 4 + 4 * 4 + 8 + 4 + name_len + 4;
	for (size_t i = 0; i < s->count; i++)
		size += 8 + s->recs[i].len;
	uint8_t *buf = malloc(size), *p = buf;
	if (!buf)
		return -1;
	memcpy(p, "J2RS", 4);
	p += 4;
	put32(&p, FORMAT);
	put32(&p, s->version);
	put32(&p, (uint32_t)s->next_id);
	put32(&p, (uint32_t)s->count);
	put64(&p, (uint64_t)s->modified_ms);
	put32(&p, (uint32_t)name_len);
	memcpy(p, s->name, name_len);
	p += name_len;
	for (size_t i = 0; i < s->count; i++) {
		put32(&p, (uint32_t)s->recs[i].id);
		put32(&p, s->recs[i].len);
		if (s->recs[i].len)
			memcpy(p, s->recs[i].data, s->recs[i].len);
		p += s->recs[i].len;
	}
	put32(&p, crc32(buf, (size_t)(p - buf)));

	char tmp[1100];
	snprintf(tmp, sizeof tmp, "%s.%lu.tmp", path, rms_os_pid());
	FILE *f = rms_os_fopen(tmp, "wb");
	int ok = f != NULL;
	if (f) {
		ok = fwrite(buf, 1, size, f) == size && fflush(f) == 0 && rms_os_sync(f) == 0;
		ok = fclose(f) == 0 && ok;
	}
	free(buf);
	if (ok && rms_os_replace(tmp, path) == 0)
		return 0;
	rms_os_remove(tmp);
	return -1;
}

static uint8_t *read_all(const char *path, size_t *size, int *status)
{
	FILE *f = rms_os_fopen(path, "rb");
	if (!f) {
		*status = rms_os_missing() ? 1 : -2;
		return NULL;
	}
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t *buf = n >= 0 && (unsigned long)n <= MAX_FILE ? malloc((size_t)n + 1) : NULL;
	if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
		*status = n > (long)MAX_FILE ? -1 : -2; /* too big is damage; a failed read is not */
		free(buf);
		fclose(f);
		return NULL;
	}
	fclose(f);
	*size = (size_t)n;
	return buf;
}

/* Parses a validated buffer; NULL if a length does not fit (a CRC-clean file of another format). */
static RmsStore *parse(const uint8_t *buf, size_t size)
{
	const uint8_t *p = buf + 28, *end = buf + size - 4;
	uint32_t count = get32(buf + 16), name_len = get32(p);
	p += 4;
	if (name_len > RMS_MAX_NAME * 4u || (size_t)(end - p) < name_len)
		return NULL;
	char name[RMS_MAX_NAME * 4 + 1];
	memcpy(name, p, name_len);
	name[name_len] = 0;
	p += name_len;
	RmsStore *s = rms_store_new(name);
	if (!s)
		return NULL;
	int32_t next_id = (int32_t)get32(buf + 12);
	s->next_id = 1;
	for (uint32_t i = 0; i < count; i++) {
		if (end - p < 8)
			goto bad;
		int32_t id = (int32_t)get32(p);
		uint32_t len = get32(p + 4);
		p += 8;
		if ((size_t)(end - p) < len || id <= 0 || (s->count && id <= s->recs[s->count - 1].id))
			goto bad;
		s->next_id = id; /* rms_store_add hands out next_id: put the record under its own id */
		if (id >= next_id || rms_store_add(s, p, len) != id)
			goto bad;
		p += len;
	}
	if (p != end)
		goto bad;
	s->version = get32(buf + 8);
	s->next_id = next_id;
	s->modified_ms = (int64_t)((uint64_t)get32(buf + 20) | (uint64_t)get32(buf + 24) << 32);
	return s;
bad:
	rms_store_free(s);
	return NULL;
}

RmsStore *rms_file_load(const char *path, int *status)
{
	size_t size = 0;
	*status = 0;
	uint8_t *buf = read_all(path, &size, status);
	if (!buf)
		return NULL;
	RmsStore *s = NULL;
	if (size >= 36 && memcmp(buf, "J2RS", 4) == 0 && get32(buf + 4) == FORMAT && crc32(buf, size - 4) == get32(buf + size - 4))
		s = parse(buf, size);
	free(buf);
	if (!s)
		*status = -1;
	return s;
}

static void remove_tmp(const char *name, void *dir)
{
	char path[1200];
	snprintf(path, sizeof path, "%s%s", (const char *)dir, name);
	rms_os_remove(path);
}

int rms_file_clean(const char *dir)
{
	return rms_os_list(dir, ".tmp", remove_tmp, (void *)dir);
}
