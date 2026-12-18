/*
 * zip.c - zip (JAR) directory reader and entry extraction.
 * Source: PKWARE APPNOTE 6.3 sections 4.3.7 (local header), 4.3.12 (central directory), 4.3.16 (end record).
 * Reliability: certain for stored and deflated entries.
 */
#include "zip.h"
#include "inflate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t rd16(const uint8_t *p)
{
	return (uint32_t)p[0] | (uint32_t)p[1] << 8;
}

static uint32_t rd32(const uint8_t *p)
{
	return rd16(p) | rd16(p + 2) << 16;
}

uint8_t *zip_read_file(const char *path, size_t *size)
{
	FILE *f = fopen(path, "rb");
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t *buf = n >= 0 ? malloc((size_t)n + 1) : NULL;
	if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) {
		free(buf);
		buf = NULL;
	}
	fclose(f);
	if (buf)
		*size = (size_t)n;
	return buf;
}

/* Finds the end-of-central-directory record (it may be followed by a comment). */
static long find_end_record(const uint8_t *d, size_t size)
{
	if (size < 22)
		return -1;
	size_t stop = size > 22 + 65535 ? size - 22 - 65535 : 0;
	for (size_t i = size - 22 + 1; i-- > stop;)
		if (rd32(d + i) == 0x06054b50u)
			return (long)i;
	return -1;
}

static int read_directory(Zip *z, size_t dir_off, int count)
{
	z->entries = calloc((size_t)count, sizeof(ZipEntry));
	if (!z->entries)
		return -1;
	size_t p = dir_off;
	for (int i = 0; i < count; i++) {
		if (p + 46 > z->size || rd32(z->data + p) != 0x02014b50u)
			return -1;
		const uint8_t *h = z->data + p;
		uint32_t nlen = rd16(h + 28), xlen = rd16(h + 30), clen = rd16(h + 32);
		if (p + 46 + nlen > z->size)
			return -1;
		ZipEntry *e = &z->entries[i];
		e->method = rd16(h + 10);
		e->crc = rd32(h + 16);
		e->comp_size = rd32(h + 20);
		e->size = rd32(h + 24);
		e->local_offset = rd32(h + 42);
		e->name = malloc(nlen + 1);
		if (!e->name)
			return -1;
		memcpy(e->name, h + 46, nlen);
		e->name[nlen] = 0;
		z->count = i + 1;
		p += 46 + nlen + xlen + clen;
	}
	return 0;
}

int zip_open(Zip *z, const char *path)
{
	memset(z, 0, sizeof(*z));
	z->data = zip_read_file(path, &z->size);
	if (!z->data) {
		fprintf(stderr, "zip: cannot read %s\n", path);
		return -1;
	}
	long end = find_end_record(z->data, z->size);
	if (end < 0) {
		fprintf(stderr, "zip: %s is not a zip file\n", path);
		zip_close(z);
		return -1;
	}
	int count = (int)rd16(z->data + end + 10);
	size_t dir_off = rd32(z->data + end + 16);
	if (dir_off >= z->size || read_directory(z, dir_off, count) != 0) {
		fprintf(stderr, "zip: bad central directory in %s\n", path);
		zip_close(z);
		return -1;
	}
	return 0;
}

void zip_close(Zip *z)
{
	for (int i = 0; i < z->count; i++)
		free(z->entries[i].name);
	free(z->entries);
	free(z->data);
	memset(z, 0, sizeof(*z));
}

int zip_find(const Zip *z, const char *name)
{
	for (int i = 0; i < z->count; i++)
		if (strcmp(z->entries[i].name, name) == 0)
			return i;
	return -1;
}

uint8_t *zip_extract(const Zip *z, int i, size_t *size)
{
	if (i < 0 || i >= z->count)
		return NULL;
	const ZipEntry *e = &z->entries[i];
	size_t lo = e->local_offset;
	if (lo + 30 > z->size || rd32(z->data + lo) != 0x04034b50u)
		return NULL;
	size_t start = lo + 30 + rd16(z->data + lo + 26) + rd16(z->data + lo + 28);
	if (start + e->comp_size > z->size)
		return NULL;
	uint8_t *out = malloc(e->size ? e->size : 1);
	if (!out)
		return NULL;
	long n = -1;
	if (e->method == 0 && e->comp_size == e->size) {
		memcpy(out, z->data + start, e->size);
		n = (long)e->size;
	} else if (e->method == 8) {
		n = inflate_raw(z->data + start, e->comp_size, out, e->size);
	}
	if (n != (long)e->size || crc32_zip(out, e->size) != e->crc) {
		free(out);
		return NULL;
	}
	*size = e->size;
	return out;
}
