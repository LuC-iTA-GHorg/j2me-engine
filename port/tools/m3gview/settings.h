/*
 * settings.h - reads a one-line setting file (settings/<name>.txt) of the user's PC.
 */
#ifndef SETTINGS_H
#define SETTINGS_H

#include <stddef.h>

/* Reads the first line that is not empty and does not start with '#'; returns 0 on success. */
int settings_read(const char *dir, const char *name, char *out, size_t outsz);

#endif
