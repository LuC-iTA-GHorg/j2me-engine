/*
 * j2icon.c - command line of the j2icon tool (see j2icon.h and README.md):
 *   j2icon <game.jar> --out <dir> --name <exe name> [--version a.b.c] [--copyright <text>]
 * Writes in <dir>: <name>.ico (16, 24, 32, 48, 64 and 256 pixels, from the icon that the JAR manifest names),
 * <name>_icon.png (the 256-pixel image, to look at), <name>.manifest and <name>.rc. A JAR without an icon gives
 * no .ico and a script without ICON. Reliability: certain.
 */
#include "j2icon.h"
#include "icon_image.h"
#include "m3g_png.h"
#include "manifest.h"
#include "zip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int sizes[] = {256, 64, 48, 32, 24, 16};
#define NSIZES ((int)(sizeof sizes / sizeof sizes[0]))

/* Path dir/name+suffix with forward slashes (the resource script reads them with windres and rc alike). */
static void path_of(char *out, size_t cap, const char *dir, const char *name, const char *suffix)
{
	snprintf(out, cap, "%s/%s%s", dir, name, suffix);
	for (char *p = out; *p; p++)
		if (*p == '\\')
			*p = '/';
}

/* The icon of the manifest, decoded and written as .ico and preview PNG. 0 written, 1 none, -1 error. */
static int make_icon(const Zip *z, const char *mf, size_t mfsize, const char *dir, J2iconInfo *in)
{
	char entry[256], png_path[1024];
	size_t len = 0;
	int w = 0, h = 0, rc = -1, i = 0;
	if (manifest_icon(mf, mfsize, entry, sizeof entry) < 0 || zip_find(z, entry) < 0) {
		fprintf(stderr, "j2icon: the manifest names no icon present in the JAR: no icon\n");
		return 1;
	}
	uint8_t *png = zip_extract(z, zip_find(z, entry), &len), *rgba = png ? m3g_png_decode(png, len, &w, &h) : NULL;
	uint8_t *imgs[NSIZES];
	free(png);
	if (!rgba) {
		fprintf(stderr, "j2icon: %s is not a PNG this tool reads\n", entry);
		return -1;
	}
	for (; i < NSIZES && (imgs[i] = icon_resize(rgba, w, h, sizes[i])) != NULL; i++)
		;
	path_of(in->ico, sizeof in->ico, dir, in->name, ".ico");
	path_of(png_path, sizeof png_path, dir, in->name, "_icon.png");
	if (i == NSIZES && j2icon_write_ico(in->ico, imgs, sizes, NSIZES) == 0 && m3g_png_write(png_path, imgs[0], 256, 256) == 0) {
		printf("j2icon: icon %s (%dx%d) -> %s\n", entry, w, h, in->ico);
		rc = 0;
	}
	while (i-- > 0)
		free(imgs[i]);
	free(rgba);
	return rc;
}

static void read_info(const char *mf, size_t size, J2iconInfo *in)
{
	if (manifest_value(mf, size, "MIDlet-Name", in->title, sizeof in->title) <= 0)
		snprintf(in->title, sizeof in->title, "%s", in->name);
	if (manifest_value(mf, size, "MIDlet-Vendor", in->vendor, sizeof in->vendor) <= 0)
		snprintf(in->vendor, sizeof in->vendor, "its publisher");
	if (manifest_value(mf, size, "MIDlet-Version", in->game_version, sizeof in->game_version) <= 0)
		snprintf(in->game_version, sizeof in->game_version, "(unknown version)");
}

static int usage(void)
{
	fprintf(stderr, "usage: j2icon <game.jar> --out <dir> --name <exe name> [--version a.b.c] [--copyright <text>]\n");
	return 2;
}

int main(int argc, char **argv)
{
	J2iconInfo in;
	const char *jar = NULL, *dir = NULL;
	char rc_path[1024];
	memset(&in, 0, sizeof in);
	in.version = "0.0.0";
	in.copyright = "Port: all rights reserved by its author";
	for (int i = 1; i < argc; i++) {
		const char *next = i + 1 < argc ? argv[i + 1] : NULL;
		if (!strcmp(argv[i], "--out") && next) dir = argv[++i];
		else if (!strcmp(argv[i], "--name") && next) in.name = argv[++i];
		else if (!strcmp(argv[i], "--version") && next) in.version = argv[++i];
		else if (!strcmp(argv[i], "--copyright") && next) in.copyright = argv[++i];
		else if (argv[i][0] != '-' && !jar) jar = argv[i];
		else return usage();
	}
	if (!jar || !dir || !in.name)
		return usage();
	const char *base = jar + strlen(jar);
	while (base > jar && base[-1] != '/' && base[-1] != '\\')
		base--;
	snprintf(in.jar_file, sizeof in.jar_file, "%s", base);
	Zip z;
	size_t mfsize = 0;
	if (zip_open(&z, jar) != 0)
		return 1;
	int mi = zip_find(&z, "META-INF/MANIFEST.MF");
	char *mf = mi >= 0 ? (char *)zip_extract(&z, mi, &mfsize) : NULL;
	read_info(mf, mf ? mfsize : 0, &in);
	int icon = make_icon(&z, mf, mf ? mfsize : 0, dir, &in);
	free(mf);
	zip_close(&z);
	path_of(in.manifest, sizeof in.manifest, dir, in.name, ".manifest");
	path_of(rc_path, sizeof rc_path, dir, in.name, ".rc");
	if (icon < 0 || j2icon_write_manifest(in.manifest, &in) != 0 || j2icon_write_rc(rc_path, &in) != 0) {
		fprintf(stderr, "j2icon: cannot write the resources in %s\n", dir);
		return 1;
	}
	return 0;
}
