/*
 * m3gview_scene.c - the meshes of the game and the test scene.
 *
 * The user ids are the ones the game looks up with World.find (see docs/FORMATI.md of the dev repository); the
 * camera follows the game: Camera.setPerspective(fov * (h/w * 0.7 + 0.3), w/h * 0.7 + 0.3, 10, 10000) and a
 * camera-to-world transform that is a pure translation (the camera looks along -Z).
 */
#include <math.h>
#include <stdio.h>

#include "m3gview.h"

const int kGameMeshIds[] = {7, 8, 9, 10, 11, 12, 13, 20, 21, 22, 23, 30, 31, 32, 33, 40, 41, 42, 43};
const int kGameMeshIdCount = 19;

void scene_game_camera(M3GCamera *cam, float fov, int w, int h)
{
    float aspect = (float)w / (float)h * 0.7f + 0.3f, fscale = (float)h / (float)w * 0.7f + 0.3f;
    m3g_camera_set_perspective(cam, fov * fscale, aspect, 10.0f, 10000.0f);
}

void scene_translation(M3GMatrix *m, float x, float y, float z)
{
    m3g_mat_identity(m);
    m3g_mat_post_translate(m, x, y, z);
}

/* Projects a point like the game does (class_3.method_21): view, projection, then to screen pixels. */
void scene_project(const M3GCamera *cam, const M3GMatrix *cam_to_world, int w, int h, float p[4])
{
    M3GMatrix view = *cam_to_world, proj;
    m3g_mat_invert(&view);
    m3g_mat_apply(&view, p, p);
    m3g_camera_projection(cam, &proj);
    m3g_mat_apply(&proj, p, p);
    p[0] = 0.5f * (float)w * p[0] / p[3] + (float)(w >> 1);
    p[1] = -0.5f * (float)h * p[1] / p[3] + (float)(h >> 1);
}

/* The camera distance the game computes at start (House.method_127): from z = 128 in steps of 100 until the point
 * (0, -384, 128) is projected at most 33 pixels below the middle of the screen. Uses the 60 degree start camera. */
float scene_game_camera_z(int w, int h)
{
    M3GCamera *cam = m3g_camera_create();
    float z = 128.0f;
    int y = h;
    scene_game_camera(cam, 60.0f, w, h);
    while (y > 33 && z < 20000.0f) {
        M3GMatrix m;
        float p[4] = {0.0f, -384.0f, 128.0f, 1.0f};
        z += 100.0f;
        scene_translation(&m, 0.0f, 0.0f, z);
        scene_project(cam, &m, w, h, p);
        y = (int)(p[1] - 0.5f * (float)h);
    }
    m3g_camera_free(cam);
    return z;
}

/* What the game does to every mesh it loads (class_10.method_197): remove the Material, texture blending REPLACE (228)
 * and wrapping CLAMP (240). Calling it twice is harmless. */
void scene_prepare_game_mesh(M3GMesh *m)
{
    uint32_t i;
    for (i = 0; i < m->nsub; i++) {
        M3GAppearance *a = m->sub[i].appearance;
        if (!a) continue;
        m3g_appearance_set_material(a, NULL);
        if (a->ntex > 0 && a->tex[0]) {
            m3g_texture_set_blending(a->tex[0], M3G_FUNC_REPLACE);
            m3g_texture_set_wrapping(a->tex[0], M3G_WRAP_CLAMP, M3G_WRAP_CLAMP);
        }
    }
}
