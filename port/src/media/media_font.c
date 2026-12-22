/*
 * media_font.c - finds and loads the SoundFont. Search order: the file named by the environment variable
 * J2ME_SOUNDFONT, then GeneralUser-GS.sf2 in the folder of the program (the reduced one of a built game), then
 * $J2ME_TOOLS/soundfont/GeneralUser-GS.sf2, then GeneralUser-GS.sf2, tools/soundfont/... and engine/tools/soundfont/...
 * under the current folder, the folder of the program and its parent and grandparent.
 * The file is not part of the repository (docs/AUDIO.md). Without it the music keeps time but is silent.
 * Reliability: certain.
 */
#include "media.h"
#include "synth.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif

#define FONT_NAME "GeneralUser-GS.sf2"

static const char *const relative[] = {FONT_NAME, "tools/soundfont/" FONT_NAME, "engine/tools/soundfont/" FONT_NAME};
static const char *const up[] = {"", "../", "../../"};

/* Folder of the running program with a trailing separator, or "" when unknown. */
static void exe_dir(char *out, size_t n)
{
	out[0] = 0;
#ifdef _WIN32
	DWORD len = GetModuleFileNameA(NULL, out, (DWORD)n);
	if (len == 0 || len >= n) {
		out[0] = 0;
		return;
	}
#else
	ssize_t len = readlink("/proc/self/exe", out, n - 1);
	if (len <= 0)
		return;
	out[len] = 0;
#endif
	char *slash = strrchr(out, '/');
	char *back = strrchr(out, '\\');
	if (back > slash)
		slash = back;
	if (slash)
		slash[1] = 0;
	else
		out[0] = 0;
}

static int try_load(const char *path)
{
	FILE *f = fopen(path, "rb");
	if (!f)
		return 0;
	fclose(f);
	return synth_load_font(path);
}

static int search(void)
{
	char dir[1024], path[1400];
	const char *env = getenv("J2ME_SOUNDFONT");
	if (env && *env) {
		if (try_load(env))
			return 1;
		fprintf(stderr, "j2me media: cannot load the SoundFont named by J2ME_SOUNDFONT\n");
	}
	exe_dir(dir, sizeof dir);
	if (*dir) {
		snprintf(path, sizeof path, "%s" FONT_NAME, dir);
		if (try_load(path))
			return 1;
	}
	const char *tools = getenv("J2ME_TOOLS");
	if (tools && *tools) {
		snprintf(path, sizeof path, "%s/soundfont/" FONT_NAME, tools);
		if (try_load(path))
			return 1;
	}
	const char *bases[2] = {"", dir};
	for (int b = 0; b < 2; b++)
		for (int u = 0; u < 3; u++)
			for (int r = 0; r < 3; r++) {
				if (b == 0 && u > 0)
					continue;
				snprintf(path, sizeof path, "%s%s%s", bases[b], up[u], relative[r]);
				if (try_load(path))
					return 1;
			}
	return 0;
}

int media_load_soundfont(void)
{
	static int tried, loaded;
	if (!tried) {
		tried = 1;
		if (!synth_available()) {
			fprintf(stderr, "j2me media: built without TinySoundFont (port/third_party/tsf.h): music will be silent\n");
			return 0;
		}
		loaded = synth_font_loaded() || search();
		if (!loaded)
			fprintf(stderr, "j2me media: no SoundFont found (set J2ME_SOUNDFONT, see docs/AUDIO.md): music will be silent\n");
	}
	return loaded;
}
