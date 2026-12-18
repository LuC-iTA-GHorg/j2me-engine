/*
 * zip.h - read-only access to the entries of a zip (JAR) file held in memory.
 * Source: PKWARE APPNOTE (end of central directory, central directory, local headers). Reliability: certain.
 * Only "stored" (0) and "deflated" (8) entries are supported; no zip64, no encryption.
 */
#ifndef J2ME_ZIP_H
#define J2ME_ZIP_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
	char *name;           /* entry name, NUL-terminated */
	uint32_t method;      /* 0 stored, 8 deflated */
	uint32_t crc;
	uint32_t comp_size;
	uint32_t size;
	uint32_t local_offset;
} ZipEntry;

typedef struct {
	uint8_t *data; /* whole file */
	size_t size;
	ZipEntry *entries;
	int count;
} Zip;

/* Reads a file fully into memory. Returns NULL on failure; *size receives its length. */
uint8_t *zip_read_file(const char *path, size_t *size);

/* Opens a zip file from disk. Returns 0 on success, -1 on failure (message on stderr). */
int zip_open(Zip *z, const char *path);
void zip_close(Zip *z);

/* Index of the entry with this name (exact match), or -1. */
int zip_find(const Zip *z, const char *name);

/* Uncompressed bytes of entry i (malloc'd, caller frees), CRC checked. NULL on failure. */
uint8_t *zip_extract(const Zip *z, int i, size_t *size);

#endif
