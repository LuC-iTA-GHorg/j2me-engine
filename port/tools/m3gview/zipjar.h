/*
 * zipjar.h - reads one entry of a ZIP/JAR file into memory (stored or deflated entries).
 */
#ifndef ZIPJAR_H
#define ZIPJAR_H

#include <stddef.h>
#include <stdint.h>

/* Returns a malloc'd copy of the entry `name`, or NULL (message in err). */
uint8_t *zipjar_read(const char *jar_path, const char *name, size_t *size, char *err, size_t errsz);

#endif
