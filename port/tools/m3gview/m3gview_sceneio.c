/*
 * m3gview_sceneio.c - scene description files and their rendering.
 *
 * A scene file is a text file with one command per line ('#' starts a comment):
 *   camera X Y FOV [Z]      camera at (X, Y, Z or the game's distance), vertical field of view FOV before the game's factor
 *   bg R G B                background color of the target
 *   clip X Y W H            clip rectangle of the 2D Graphics at bindTarget (the viewport stays the whole screen)
 *   mesh ID X Y Z RZ RY     mesh with user id ID: translate(X,Y,Z), rotate RZ degrees about Z, then RY about Y
 * The mesh transform order is the one the game uses (class_10: postTranslate, postRotate Z, postRotate Y).
 * The same file is read by the Java reference program that renders the scene with the emulator's M3G.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m3gview.h"

#define MAX_MESHES 64

typedef struct SceneMesh {
    int id;
    float x, y, z, rz, ry;
} SceneMesh;

typedef struct Scene {
    float cam_x, cam_y, cam_z, fov;
    int bg[3], clip[4];
    int nmeshes;
    SceneMesh mesh[MAX_MESHES];
} Scene;

static int parse_scene(const char *path, Scene *s)
{
    char line[256];
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "m3gview: cannot read scene %s\n", path);
        return -1;
    }
    memset(s, 0, sizeof *s);
    s->fov = 55.0f;
    s->bg[0] = 120; s->bg[1] = 170; s->bg[2] = 220;
    s->clip[2] = VIEW_W;
    s->clip[3] = VIEW_H;
    while (fgets(line, sizeof line, f)) {
        SceneMesh m;
        if (sscanf(line, "camera %f %f %f %f", &s->cam_x, &s->cam_y, &s->fov, &s->cam_z) >= 3) continue;
        if (sscanf(line, "bg %d %d %d", &s->bg[0], &s->bg[1], &s->bg[2]) == 3) continue;
        if (sscanf(line, "clip %d %d %d %d", &s->clip[0], &s->clip[1], &s->clip[2], &s->clip[3]) == 4) continue;
        if (sscanf(line, "mesh %d %f %f %f %f %f", &m.id, &m.x, &m.y, &m.z, &m.rz, &m.ry) == 6 && s->nmeshes < MAX_MESHES) {
            s->mesh[s->nmeshes++] = m;
        }
    }
    fclose(f);
    return 0;
}

int render_scene_file(const M3GFile *f, const char *scene_path, const char *out_png, int scale, const char *hd_dir)
{
    Scene s;
    Target t;
    M3GCamera *cam;
    M3GMatrix cw;
    M3GObject *world = f->roots[f->nroots - 1];
    float z = scene_game_camera_z(VIEW_W, VIEW_H);
    int i, rc = 0;
    if (parse_scene(scene_path, &s) != 0 || target_open(&t, scale, hd_dir, hd_dir != NULL) != 0) {
        return 1;
    }
    cam = m3g_camera_create();
    scene_game_camera(cam, s.fov, VIEW_W, VIEW_H);
    scene_translation(&cw, s.cam_x, s.cam_y, s.cam_z != 0.0f ? s.cam_z : z);
    target_fill(&t, (uint8_t)s.bg[0], (uint8_t)s.bg[1], (uint8_t)s.bg[2]);
    m3g_bind_target(t.r, s.clip[0], s.clip[1], s.clip[2], s.clip[3], scale);
    m3g_set_viewport(t.r, 0, 0, VIEW_W, VIEW_H);
    m3g_set_camera(t.r, cam, &cw);
    for (i = 0; i < s.nmeshes; i++) {
        M3GObject *m = m3g_find(world, (uint32_t)s.mesh[i].id);
        M3GMatrix mm;
        if (!m || m->type != M3G_T_MESH) {
            fprintf(stderr, "m3gview: mesh %d not found\n", s.mesh[i].id);
            rc = 1;
            continue;
        }
        scene_prepare_game_mesh((M3GMesh *)m);
        scene_translation(&mm, s.mesh[i].x, s.mesh[i].y, s.mesh[i].z);
        m3g_mat_post_rotate(&mm, s.mesh[i].rz, 0.0f, 0.0f, 1.0f);
        m3g_mat_post_rotate(&mm, s.mesh[i].ry, 0.0f, 1.0f, 0.0f);
        m3g_render(t.r, (M3GNode *)m, &mm);
    }
    m3g_release_target(t.r);
    rc |= target_save(&t, out_png);
    printf("camera distance %g\n", z);
    m3g_camera_free(cam);
    target_close(&t);
    return rc;
}
