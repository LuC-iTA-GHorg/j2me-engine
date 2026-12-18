/*
 * j2icon.h - the j2icon tool: Windows resources of a game executable from the user's own JAR (icon, version
 * information, application manifest). Nothing it writes may be committed: the icon is derived from the game.
 */
#ifndef J2ICON_H
#define J2ICON_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
	const char *name;      /* executable name without .exe */
	const char *version;   /* version of the port, "a.b.c" */
	const char *copyright; /* copyright line of the port */
	char title[128];       /* MIDlet-Name */
	char vendor[128];      /* MIDlet-Vendor */
	char game_version[64]; /* MIDlet-Version */
	char jar_file[128];    /* file name of the JAR, without its folder */
	char ico[1024];        /* path of the .ico, empty when the JAR has no icon */
	char manifest[1024];   /* path of the application manifest */
} J2iconInfo;

/* Writes a .ico with one image per size (RGBA, square): 32-bit BMP up to 128 pixels, PNG above. 0 or -1. */
int j2icon_write_ico(const char *path, uint8_t *const *imgs, const int *sizes, int n);

/* Writes the application manifest (asInvoker, Windows 10 compatibility). 0 or -1. */
int j2icon_write_manifest(const char *path, const J2iconInfo *info);

/* Writes the resource script: ICON (when info->ico is set), RT_MANIFEST and VERSIONINFO. 0 or -1. */
int j2icon_write_rc(const char *path, const J2iconInfo *info);

#endif
