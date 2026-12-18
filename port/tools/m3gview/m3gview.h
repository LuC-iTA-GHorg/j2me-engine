/*
 * m3gview.h - shared declarations of the m3gview test tool.
 */
#ifndef M3GVIEW_H
#define M3GVIEW_H

#include "m3g.h"

#define VIEW_W 240
#define VIEW_H 320

/* An SDL software renderer drawing into an RGBA surface, with an M3G renderer on top. */
typedef struct Target {
    struct SDL_Surface *surf;
    struct SDL_Renderer *ren;
    M3GRenderer *r;
    int scale;
} Target;

int target_open(Target *t, int scale, const char *hd_dir, int hd);
void target_close(Target *t);
void target_fill(Target *t, uint8_t r, uint8_t g, uint8_t b);
int target_save(Target *t, const char *path);
/* Reads a scene description file and renders it (see research/m3g/scenes in the dev repository). */
int render_scene_file(const M3GFile *f, const char *scene_path, const char *out_png, int scale, const char *hd_dir);
/* Compares two PNG files: prints difference statistics and writes a side-by-side image (A | B | difference x4). */
int diff_images(const char *a_path, const char *b_path, const char *out_png);
/* Prints the bounding box of the pixels that differ from a background color. */
int bbox_image(const char *png, int r, int g, int b);
/* Puts two PNG files of the same height side by side. */
int side_by_side(const char *a_path, const char *b_path, const char *out_png);
/* Writes an enlarged crop of a PNG. */
int zoom_image(const char *in_png, int x, int y, int w, int h, int factor, const char *out_png);

/* Prints every object of the file (type, index, user id, main fields) and a summary. Returns the number of unknown objects. */
int dump_file(const M3GFile *f, int verbose);
/* The meshes the game looks up by user id (list in m3gview_scene.c). */
extern const int kGameMeshIds[];
extern const int kGameMeshIdCount;
/* Renders every game mesh and the test scene to PNG files in `outdir`; hd_dir may be NULL. Returns 0 on success. */
int render_all(M3GFile *f, const char *outdir, const char *hd_dir, int scale);
/* Checks the loader paths the game file does not use (zlib sections) and the matrix inverse. Returns 0 if all pass. */
int selftest(const uint8_t *data, size_t size);
/* Dumps the textures (original, and HD when hd_dir is set) of the file to PNG. */
int dump_textures(const M3GFile *f, const char *outdir, const char *hd_dir);

void scene_game_camera(M3GCamera *cam, float fov, int w, int h);
void scene_translation(M3GMatrix *m, float x, float y, float z);
void scene_project(const M3GCamera *cam, const M3GMatrix *cam_to_world, int w, int h, float p[4]);
float scene_game_camera_z(int w, int h);
void scene_prepare_game_mesh(M3GMesh *m);

#endif
