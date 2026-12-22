/*
 * m3g_scene.c - object ownership, Object3D.find, transforms, camera helpers, objects made by the API (Camera,
 * Background, Image2D, Texture2D).
 *
 * Source: JSR-184 v1.1 javadoc (Object3D.find, Transformable, Camera, Appearance, Texture2D; Image2D(int, int, int):
 * pixels initialized to opaque white; Texture2D defaults).
 * Status: certain, except the search order of find (the specification does not fix it; user ids of the target
 * game's file are unique among the objects the game looks up, checked by tools/m3gview).
 */
#include "m3g.h"
#include "m3g_internal.h"

static uint32_t g_mark;

const char *m3g_type_name(int type)
{
    static const char *const names[23] = {
        "Header", "AnimationController", "AnimationTrack", "Appearance", "Background", "Camera", "CompositingMode",
        "Fog", "PolygonMode", "Group", "Image2D", "TriangleStripArray", "Light", "Material", "Mesh", "MorphingMesh",
        "SkinnedMesh", "Texture2D", "Sprite3D", "KeyframeSequence", "VertexArray", "VertexBuffer", "World"};
    if (type == M3G_T_EXTERNAL) {
        return "ExternalReference";
    }
    return (type >= 0 && type < 23) ? names[type] : "?";
}

/* Frees an object and what it owns (not the objects it points to). */
static void m3g_object_free(M3GObject *o)
{
    if (!o) {
        return;
    }
    switch (o->type) {
    case M3G_T_IMAGE2D: {
        M3GImage2D *im = (M3GImage2D *)o;
        if (im->gpu && im->gpu_free) im->gpu_free(im->gpu);
        free(im->rgba);
        break;
    }
    case M3G_T_APPEARANCE: free(((M3GAppearance *)o)->tex); break;
    case M3G_T_VERTEX_ARRAY: free(((M3GVertexArray *)o)->data); break;
    case M3G_T_STRIP_ARRAY:
        free(((M3GStripArray *)o)->indices);
        free(((M3GStripArray *)o)->strip_len);
        break;
    case M3G_T_GROUP: case M3G_T_WORLD: free(((M3GGroup *)o)->children); break;
    case M3G_T_MESH: free(((M3GMesh *)o)->sub); break;
    default: break;
    }
    free(o);
}

void m3g_file_free(M3GFile *f)
{
    uint32_t i;
    if (!f) {
        return;
    }
    for (i = 1; f->objs && i <= f->count; i++) {
        m3g_object_free(f->objs[i]);
    }
    free(f->objs);
    free(f->roots);
    free(f);
}

static M3GObject *find_rec(M3GObject *o, uint32_t id);

static M3GObject *find_in(M3GObject *const *list, uint32_t n, uint32_t id)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        M3GObject *r = find_rec(list[i], id);
        if (r) {
            return r;
        }
    }
    return NULL;
}

static M3GObject *find_children(M3GObject *o, uint32_t id)
{
    M3GObject *refs[8];
    uint32_t n = 0, i;
    M3GObject *r;
    switch (o->type) {
    case M3G_T_GROUP: case M3G_T_WORLD: {
        M3GGroup *g = (M3GGroup *)o;
        for (i = 0; i < g->nchildren; i++) if ((r = find_rec(&g->children[i]->o, id))) return r;
        if (o->type == M3G_T_WORLD) {
            refs[n++] = (M3GObject *)((M3GWorld *)o)->active_camera;
            refs[n++] = (M3GObject *)((M3GWorld *)o)->background;
        }
        break;
    }
    case M3G_T_MESH: {
        M3GMesh *m = (M3GMesh *)o;
        for (i = 0; i < m->nsub; i++) {
            if ((r = find_rec((M3GObject *)m->sub[i].indices, id)) ||
                (r = find_rec((M3GObject *)m->sub[i].appearance, id))) return r;
        }
        refs[n++] = (M3GObject *)m->vb;
        break;
    }
    case M3G_T_APPEARANCE: {
        M3GAppearance *a = (M3GAppearance *)o;
        refs[n++] = (M3GObject *)a->compositing; refs[n++] = (M3GObject *)a->fog;
        refs[n++] = (M3GObject *)a->polygon; refs[n++] = (M3GObject *)a->material;
        for (i = 0; i < a->ntex; i++) if ((r = find_rec(&a->tex[i]->o, id))) return r;
        break;
    }
    case M3G_T_TEXTURE2D: refs[n++] = &((M3GTexture2D *)o)->image->o; break;
    case M3G_T_BACKGROUND: refs[n++] = (M3GObject *)((M3GBackground *)o)->image; break;
    case M3G_T_VERTEX_BUFFER: {
        M3GVertexBuffer *vb = (M3GVertexBuffer *)o;
        refs[n++] = &vb->positions->o; refs[n++] = (M3GObject *)vb->normals; refs[n++] = (M3GObject *)vb->colors;
        for (i = 0; i < vb->ntex; i++) if ((r = find_rec(&vb->tex[i].array->o, id))) return r;
        break;
    }
    default: break;
    }
    return find_in(refs, n, id);
}

static M3GObject *find_rec(M3GObject *o, uint32_t id)
{
    if (!o || o->mark == g_mark) {
        return NULL;
    }
    o->mark = g_mark;
    return o->user_id == id ? o : find_children(o, id);
}

M3GObject *m3g_find(M3GObject *root, uint32_t user_id)
{
    g_mark++;
    return find_rec(root, user_id);
}

void m3g_xform_composite(const M3GXform *xf, M3GMatrix *out)
{
    m3g_mat_identity(out);
    m3g_mat_post_translate(out, xf->translation[0], xf->translation[1], xf->translation[2]);
    m3g_mat_post_rotate(out, xf->angle, xf->axis[0], xf->axis[1], xf->axis[2]);
    m3g_mat_post_scale(out, xf->scale[0], xf->scale[1], xf->scale[2]);
    if (xf->has_general) {
        m3g_mat_mul(out, out, &xf->general);
    }
}

int m3g_camera_projection(const M3GCamera *cam, M3GMatrix *out)
{
    if (cam->proj_type == M3G_PROJ_GENERIC) {
        *out = cam->proj;
        return 1;
    }
    if (cam->near_d == cam->far_d) {
        return 0;
    }
    if (cam->proj_type == M3G_PROJ_PERSPECTIVE) {
        m3g_mat_perspective(out, cam->fovy, cam->aspect, cam->near_d, cam->far_d);
    } else {
        m3g_mat_parallel(out, cam->fovy, cam->aspect, cam->near_d, cam->far_d);
    }
    return 1;
}

M3GCamera *m3g_camera_create(void)
{
    M3GCamera *c = (M3GCamera *)calloc(1, sizeof *c);
    if (c) {
        c->n.o.type = M3G_T_CAMERA;
        c->n.enable_render = c->n.enable_pick = c->n.alpha_factor = 255;
        c->n.scope = 0xFFFFFFFFu;
        c->n.xf.scale[0] = c->n.xf.scale[1] = c->n.xf.scale[2] = 1.0f;
        c->n.xf.axis[2] = 1.0f;
        m3g_mat_identity(&c->n.xf.general);
        m3g_mat_identity(&c->proj);
        c->proj_type = M3G_PROJ_GENERIC;
    }
    return c;
}

void m3g_camera_free(M3GCamera *cam)
{
    free(cam);
}

void m3g_camera_set_perspective(M3GCamera *cam, float fovy_deg, float aspect, float near_d, float far_d)
{
    cam->proj_type = M3G_PROJ_PERSPECTIVE;
    cam->fovy = fovy_deg;
    cam->aspect = aspect;
    cam->near_d = near_d;
    cam->far_d = far_d;
}

void m3g_appearance_set_material(M3GAppearance *a, M3GMaterial *m)
{
    a->material = m;
}

void m3g_texture_set_blending(M3GTexture2D *t, int func)
{
    t->blending = (uint8_t)func;
}

void m3g_texture_set_wrapping(M3GTexture2D *t, int wrap_s, int wrap_t)
{
    t->wrap_s = (uint8_t)wrap_s;
    t->wrap_t = (uint8_t)wrap_t;
}

M3GBackground *m3g_background_create(void)
{
    M3GBackground *b = (M3GBackground *)calloc(1, sizeof *b);
    if (b) {
        b->o.type = M3G_T_BACKGROUND;
        b->mode_x = b->mode_y = M3G_BG_BORDER;
        b->depth_clear = b->color_clear = 1;
    }
    return b;
}

void m3g_background_free(M3GBackground *bg)
{
    free(bg);
}

M3GCompositing *m3g_compositing_create(void)
{
    M3GCompositing *m = (M3GCompositing *)calloc(1, sizeof *m);
    if (m) {
        m->o.type = M3G_T_COMPOSITING;
        m->depth_test = m->depth_write = m->color_write = m->alpha_write = 1;
        m->blending = M3G_BLEND_REPLACE;
    }
    return m;
}

void m3g_compositing_free(M3GCompositing *m)
{
    free(m);
}

void m3g_appearance_set_compositing(M3GAppearance *a, M3GCompositing *m)
{
    a->compositing = m;
}

M3GImage2D *m3g_image_create(int format, int width, int height)
{
    M3GImage2D *im = (M3GImage2D *)calloc(1, sizeof *im);
    if (!im) {
        return NULL;
    }
    im->o.type = M3G_T_IMAGE2D;
    im->format = (uint8_t)format;
    im->width = width;
    im->height = height;
    im->rgba = (uint8_t *)malloc((size_t)width * (size_t)height * 4);
    if (!im->rgba) {
        free(im);
        return NULL;
    }
    memset(im->rgba, 255, (size_t)width * (size_t)height * 4);
    return im;
}

void m3g_image_free(M3GImage2D *im)
{
    if (im && im->gpu && im->gpu_free) {
        im->gpu_free(im->gpu);
    }
    if (im) {
        free(im->rgba);
    }
    free(im);
}

M3GTexture2D *m3g_texture_create(M3GImage2D *image)
{
    M3GTexture2D *t = (M3GTexture2D *)calloc(1, sizeof *t);
    if (t) {
        t->o.type = M3G_T_TEXTURE2D;
        t->xf.scale[0] = t->xf.scale[1] = t->xf.scale[2] = 1.0f;
        t->xf.axis[2] = 1.0f;
        m3g_mat_identity(&t->xf.general);
        t->image = image;
        t->blending = M3G_FUNC_MODULATE;
        t->wrap_s = t->wrap_t = M3G_WRAP_REPEAT;
        t->level_filter = M3G_FILTER_BASE_LEVEL;
        t->image_filter = M3G_FILTER_NEAREST;
    }
    return t;
}

void m3g_texture_free(M3GTexture2D *t)
{
    free(t);
}
