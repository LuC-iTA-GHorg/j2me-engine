/*
 * manifest.h - main attributes of a JAR manifest (META-INF/MANIFEST.MF) held in memory.
 * Source: JAR File Specification (header names are case-insensitive, "name: value", a line that starts with one
 * space continues the previous one); MIDP 2.0 (MIDlet-Icon; MIDlet-<n> = "name, icon, class"). Reliability: certain.
 */
#ifndef J2ME_MANIFEST_H
#define J2ME_MANIFEST_H

#include <stddef.h>

/* Value of the attribute `key` (continuation lines joined, spaces around it removed) in out, NUL-terminated and cut
 * to cap - 1 bytes. Returns its length, or -1 if the attribute is missing. */
int manifest_value(const char *mf, size_t size, const char *key, char *out, size_t cap);

/* Resource path of the icon of the suite: MIDlet-Icon, else the icon field of MIDlet-1, without the leading '/'.
 * Returns its length, or -1 if the manifest names no icon. */
int manifest_icon(const char *mf, size_t size, char *out, size_t cap);

#endif
