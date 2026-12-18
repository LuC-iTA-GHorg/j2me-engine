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
#include "zipjar.h"

static uint8_t *read_game_file(const char *settings, char *hd, size_t hdsz, int *has_hd, size_t *size)
{
    char jar[1024], err[256];
    uint8_t *data;
    if (settings_read(settings, "jar-path", jar, sizeof jar) != 0) {
        fprintf(stderr, "m3gview: no jar-path.txt in %s\n", settings);
        return NULL;
    }
    *has_hd = settings_read(settings, "hd-path", hd, hdsz) == 0;
    data = zipjar_read(jar, "45", size, err, sizeof err);
    if (!data) {
        fprintf(stderr, "m3gview: %s\n", err);
    }
    return data;
}

static int run_command(const char *cmd, uint8_t *data, size_t size, int argc, char **argv, const char *hd, int scale)
{
    M3GFile *f = NULL;
    char err[256];
    int rc = 2;
    if (!strcmp(cmd, "selftest")) {
        return selftest(data, size);
    }
    if (m3g_load(data, size, &f, err, sizeof err) != 0) {
        fprintf(stderr, "m3gview: cannot load the M3G file: %s\n", err);
        return 1;
    }
    if (!strcmp(cmd, "dump")) rc = dump_file(f, 1) != 0;
    else if (!strcmp(cmd, "render") && argc >= 3) rc = render_all(f, argv[argc - 1], hd, scale);
    else if (!strcmp(cmd, "textures") && argc >= 3) rc = dump_textures(f, argv[argc - 1], hd);
    else if (!strcmp(cmd, "scene") && argc >= 4) rc = render_scene_file(f, argv[argc - 2], argv[argc - 1], scale, hd);
    else fprintf(stderr, "m3gview: unknown command or missing arguments: %s\n", cmd);
    m3g_file_free(f);
    return rc;
}

/* Commands that do not need the game's file. */
static int image_command(const char *cmd, int argc, char **argv)
{
    if (!strcmp(cmd, "zoom") && argc >= 9) {
        return zoom_image(argv[argc - 7], atoi(argv[argc - 6]), atoi(argv[argc - 5]), atoi(argv[argc - 4]),
                          atoi(argv[argc - 3]), atoi(argv[argc - 2]), argv[argc - 1]);
    }
    if (!strcmp(cmd, "bbox") && argc >= 6) return bbox_image(argv[argc - 4], atoi(argv[argc - 3]), atoi(argv[argc - 2]), atoi(argv[argc - 1]));
    if (!strcmp(cmd, "side") && argc >= 5) return side_by_side(argv[argc - 3], argv[argc - 2], argv[argc - 1]);
    if (!strcmp(cmd, "diff") && argc >= 5) return diff_images(argv[argc - 3], argv[argc - 2], argv[argc - 1]);
    return -1;
}

int main(int argc, char **argv)
{
    const char *settings = "settings", *cmd = NULL;
    char hd[1024];
    int i, has_hd = 0, rc, scale = 2;
    size_t size = 0;
    uint8_t *data;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--settings") && i + 1 < argc) settings = argv[++i];
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!cmd) cmd = argv[i];
    }
    if (!cmd) {
        fprintf(stderr, "usage: m3gview (dump|render|textures|scene|diff|side|zoom|selftest) ... (see the header of m3gview.c)\n");
        return 2;
    }
    if ((rc = image_command(cmd, argc, argv)) >= 0) {
        return rc;
    }
    data = read_game_file(settings, hd, sizeof hd, &has_hd, &size);
    if (!data) {
        return 1;
    }
    rc = run_command(cmd, data, size, argc, argv, has_hd ? hd : NULL, scale);
    free(data);
    return rc;
}
