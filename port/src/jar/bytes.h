/*
 * bytes.h - the byte helpers shared by the readers and writers of file formats (JAR, PNG, MIDI, M3G, SoundFont, icons,
 * record stores): integers in either byte order, the CRC-32 of zip and PNG, a whole file in memory.
 */
#ifndef J2ME_BYTES_H
#define J2ME_BYTES_H

#include <stddef.h>
#include <stdint.h>

static inline uint32_t rd_le16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static inline uint32_t rd_le32(const uint8_t *p) { return rd_le16(p) | rd_le16(p + 2) << 16; }
static inline uint32_t rd_be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static inline void wr_le16(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

static inline void wr_le32(uint8_t *p, uint32_t v)
{
	wr_le16(p, v);
	wr_le16(p + 2, v >> 16);
}

/* CRC-32 (zip polynomial) of data[0..len). */
uint32_t crc32_zip(const uint8_t *data, size_t len);

/* Reads a file fully into memory (malloc'd). Returns NULL on failure; *size receives its length. */
uint8_t *read_file_bytes(const char *path, size_t *size);

#endif
