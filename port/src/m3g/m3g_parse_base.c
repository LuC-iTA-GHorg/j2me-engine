/*
 * m3g_parse_base.c - Object3D / Transformable / Node data and the scene-graph classes
 * (Group, World, Camera, Light, Background; animation objects and Sprite/Morphing/Skinned are read and skipped).
 *
 * Source: JSR-184 v1.1 file format specification, sections 11.1-11.5, 11.9, 11.13, 11.18, 11.19, 11.26, 11.30.
 * Status: certain.
 */
#include "m3g_internal.h"

int m3g_parse_object3d(M3GLoadCtx *c, M3GReader *r, M3GObject *o)
{
    uint32_t i, n;
    o->user_id = m3g_rd_u32(r);
    n = m3g_rd_u32(r);
    for (i = 0; i < n && !r->err; i++) {
        m3g_rd_ref(c, r, M3G_T_ANIM_TRACK);
    }
    n = m3g_rd_u32(r);
    for (i = 0; i < n && !r->err; i++) {
        uint32_t len;
        m3g_rd_u32(r);              /* parameter id */
        len = m3g_rd_u32(r);
        if (len > r->n - r->pos) {
            r->err = 1;
        } else {
            r->pos += len;          /* parameter value: application-defined, not kept */
        }
    }
    return r->err ? -1 : 0;
}

int m3g_parse_xform(M3GReader *r, M3GXform *xf)
{
    int i;
    xf->scale[0] = xf->scale[1] = xf->scale[2] = 1.0f;
    xf->axis[2] = 1.0f;
    m3g_mat_identity(&xf->general);
    if (m3g_rd_bool(r)) {
        for (i = 0; i < 3; i++) xf->translation[i] = m3g_rd_f32(r);
        for (i = 0; i < 3; i++) xf->scale[i] = m3g_rd_f32(r);
        xf->angle = m3g_rd_f32(r);
        for (i = 0; i < 3; i++) xf->axis[i] = m3g_rd_f32(r);
    }
    xf->has_general = m3g_rd_bool(r);
    if (xf->has_general) {
        for (i = 0; i < 16; i++) xf->general.m[i] = m3g_rd_f32(r);
    }
    return r->err ? -1 : 0;
}

int m3g_parse_node(M3GLoadCtx *c, M3GReader *r, M3GNode *n)
{
    if (m3g_parse_object3d(c, r, &n->o) != 0 || m3g_parse_xform(r, &n->xf) != 0) {
        return -1;
    }
    n->enable_render = (uint8_t)m3g_rd_bool(r);
    n->enable_pick = (uint8_t)m3g_rd_bool(r);
    n->alpha_factor = (uint8_t)m3g_rd_u8(r);
    n->scope = m3g_rd_u32(r);
    if (m3g_rd_bool(r)) {               /* alignment: read and ignored (not used by the target game) */
        m3g_rd_u8(r);
        m3g_rd_u8(r);
        m3g_rd_ref(c, r, -1);
        m3g_rd_ref(c, r, -1);
    }
    return r->err ? -1 : 0;
}

M3GObject *m3g_parse_camera(M3GLoadCtx *c, M3GReader *r)
{
    M3GCamera *cam = (M3GCamera *)m3g_calloc_obj(c, sizeof *cam, M3G_T_CAMERA);
    int i;
    if (!cam || m3g_parse_node(c, r, &cam->n) != 0) {
        return NULL;
    }
    cam->proj_type = (uint8_t)m3g_rd_u8(r);
    if (cam->proj_type == M3G_PROJ_GENERIC) {
        for (i = 0; i < 16; i++) cam->proj.m[i] = m3g_rd_f32(r);
    } else if (cam->proj_type == M3G_PROJ_PARALLEL || cam->proj_type == M3G_PROJ_PERSPECTIVE) {
        cam->fovy = m3g_rd_f32(r);
        cam->aspect = m3g_rd_f32(r);
        cam->near_d = m3g_rd_f32(r);
        cam->far_d = m3g_rd_f32(r);
    } else {
        return NULL;
    }
    return r->err ? NULL : &cam->n.o;
}

M3GObject *m3g_parse_light(M3GLoadCtx *c, M3GReader *r)
{
    M3GLight *l = (M3GLight *)m3g_calloc_obj(c, sizeof *l, M3G_T_LIGHT);
    int i;
    if (!l || m3g_parse_node(c, r, &l->n) != 0) {
        return NULL;
    }
    for (i = 0; i < 3; i++) l->attenuation[i] = m3g_rd_f32(r);
    for (i = 0; i < 3; i++) l->color[i] = (uint8_t)m3g_rd_u8(r);
    l->mode = (uint8_t)m3g_rd_u8(r);
    l->intensity = m3g_rd_f32(r);
    l->spot_angle = m3g_rd_f32(r);
    l->spot_exponent = m3g_rd_f32(r);
    return r->err ? NULL : &l->n.o;
}

M3GObject *m3g_parse_background(M3GLoadCtx *c, M3GReader *r)
{
    M3GBackground *b = (M3GBackground *)m3g_calloc_obj(c, sizeof *b, M3G_T_BACKGROUND);
    int i;
    if (!b || m3g_parse_object3d(c, r, &b->o) != 0) {
        return NULL;
    }
    for (i = 0; i < 4; i++) b->color[i] = (uint8_t)m3g_rd_u8(r);
    b->image = (M3GImage2D *)m3g_rd_ref(c, r, M3G_T_IMAGE2D);
    b->mode_x = (uint8_t)m3g_rd_u8(r);
    b->mode_y = (uint8_t)m3g_rd_u8(r);
    for (i = 0; i < 4; i++) b->crop[i] = (int32_t)m3g_rd_u32(r);
    b->depth_clear = (uint8_t)m3g_rd_bool(r);
    b->color_clear = (uint8_t)m3g_rd_bool(r);
    return r->err ? NULL : &b->o;
}
