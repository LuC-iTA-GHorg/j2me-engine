/*
 * m3gview.c - test tool of the M3G module.
 *
 *   m3gview dump                          object tree of the game's M3G file
 *   m3gview render OUTDIR                 PNG of every game mesh (original and HD) and a contact sheet
 *   m3gview textures OUTDIR               PNG of every texture (original and HD); checks the HD file names
 *   m3gview scene SCENE.txt OUT.png       renders a scene description file
 *   m3gview diff A.png B.png OUT.png      difference statistics and an A | B | difference image
 *   m3gview side A.png B.png OUT.png      two images of the same height side by side
 *   m3gview zoom IN.png X Y W H K OUT.png enlarged crop
 *   m3gview bbox IMG.png R G B            bounding box of the pixels that differ from the background color R G B
 *   m3gview selftest                      checks the zlib section path and the matrix inverse
 * Options: --settings DIR (default "settings"), --scale 1|2 (default 2).
 * The game's JAR is named in <settings>/jar-path.txt, the optional HD folder in <settings>/hd-path.txt.
 */
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m3gview.h"
#include "settings.h"
#include "zip.h"

static uint8_t *read_game_file(const char *settings, char *hd, size_t hdsz, int *has_hd, size_t *size)
{
    char jar[1024];
    uint8_t *data = NULL;
    Zip z;
    int i;
    if (settings_read(settings, "jar-path", jar, sizeof jar) != 0) {
        fprintf(stderr, "m3gview: no jar-path.txt in %s\n", settings);
        return NULL;
    }
    *has_hd = settings_read(settings, "hd-path", hd, hdsz) == 0;
    if (zip_open(&z, jar) != 0) {
        return NULL;
    }
    i = zip_find(&z, "45");
    if (i >= 0) {
        data = zip_extract(&z, i, size);
    }
    if (!data) {
        fprintf(stderr, "m3gview: cannot read the entry 45 of %s\n", jar);
    }
    zip_close(&z);
    return data;
}

/* pos[0] is the command, pos[1..] its arguments (the options are already taken out by main). */
static int run_command(uint8_t *data, size_t size, int npos, char **pos, const char *hd, int scale)
{
    M3GFile *f = NULL;
    char err[256];
    int rc = 2;
    const char *cmd = pos[0];
    if (!strcmp(cmd, "selftest")) {
        return selftest(data, size);
    }
    if (m3g_load(data, size, &f, err, sizeof err) != 0) {
        fprintf(stderr, "m3gview: cannot load the M3G file: %s\n", err);
        return 1;
    }
    if (!strcmp(cmd, "dump")) rc = dump_file(f, 1) != 0;
    else if (!strcmp(cmd, "render") && npos >= 2) rc = render_all(f, pos[1], hd, scale);
    else if (!strcmp(cmd, "textures") && npos >= 2) rc = dump_textures(f, pos[1], hd);
    else if (!strcmp(cmd, "scene") && npos >= 3) rc = render_scene_file(f, pos[1], pos[2], scale, hd);
    else fprintf(stderr, "m3gview: unknown command or missing arguments: %s\n", cmd);
    m3g_file_free(f);
    return rc;
}

/* Commands that do not need the game's file. */
static int image_command(int npos, char **pos)
{
    const char *cmd = pos[0];
    if (!strcmp(cmd, "zoom") && npos >= 8) {
        return zoom_image(pos[1], atoi(pos[2]), atoi(pos[3]), atoi(pos[4]), atoi(pos[5]), atoi(pos[6]), pos[7]);
    }
    if (!strcmp(cmd, "bbox") && npos >= 5) return bbox_image(pos[1], atoi(pos[2]), atoi(pos[3]), atoi(pos[4]));
    if (!strcmp(cmd, "side") && npos >= 4) return side_by_side(pos[1], pos[2], pos[3]);
    if (!strcmp(cmd, "diff") && npos >= 4) return diff_images(pos[1], pos[2], pos[3]);
    return -1;
}

int main(int argc, char **argv)
{
    const char *settings = "settings";
    char hd[1024], **pos = argv + 1;
    int i, has_hd = 0, rc, scale = 2, npos = 0;
    size_t size = 0;
    uint8_t *data;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--settings") && i + 1 < argc) settings = argv[++i];
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else pos[npos++] = argv[i]; /* positional arguments, in order, over the slots already read */
    }
    if (npos == 0) {
        fprintf(stderr, "usage: m3gview (dump|render|textures|scene|diff|side|zoom|bbox|selftest) ... (see the header of m3gview.c)\n");
        return 2;
    }
    if ((rc = image_command(npos, pos)) >= 0) {
        return rc;
    }
    data = read_game_file(settings, hd, sizeof hd, &has_hd, &size);
    if (!data) {
        return 1;
    }
    rc = run_command(data, size, npos, pos, has_hd ? hd : NULL, scale);
    free(data);
    return rc;
}
