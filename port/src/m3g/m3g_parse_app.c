/*
 * m3g_parse_app.c - appearance classes: Image2D, Texture2D, Appearance, CompositingMode, PolygonMode, Material, Fog.
 *
 * Source: JSR-184 v1.1 file format specification, sections 11.3, 11.6, 11.7, 11.10, 11.15, 11.20, 11.24;
 * Image2D pixel layout from the Image2D javadoc. Status: certain.
 */
#include "m3g_internal.h"

static int bytes_per_pixel(int format)
{
    switch (format) {
    case M3G_IMG_ALPHA: case M3G_IMG_LUMINANCE: return 1;
    case M3G_IMG_LUMINANCE_ALPHA: return 2;
    case M3G_IMG_RGB: return 3;
    case M3G_IMG_RGBA: return 4;
    default: return 0;
    }
}

/* Converts one pixel specifier of the given format to RGBA (missing components are 1.0). */
static void to_rgba(int format, const uint8_t *s, uint8_t *d)
{
    d[0] = d[1] = d[2] = d[3] = 255;
    switch (format) {
    case M3G_IMG_ALPHA: d[3] = s[0]; break;
    case M3G_IMG_LUMINANCE: d[0] = d[1] = d[2] = s[0]; break;
    case M3G_IMG_LUMINANCE_ALPHA: d[0] = d[1] = d[2] = s[0]; d[3] = s[1]; break;
    case M3G_IMG_RGB: d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; break;
    default: d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3]; break;
    }
}

static int decode_pixels(M3GImage2D *im, const uint8_t *pal, uint32_t npal, const uint8_t *pix, uint32_t npix)
{
    int bpp = bytes_per_pixel(im->format);
    size_t count = (size_t)im->width * (size_t)im->height, i;
    if (npal == 0) {
        if (npix < count * (size_t)bpp) {
            return -1;
        }
        for (i = 0; i < count; i++) {
            to_rgba(im->format, pix + i * (size_t)bpp, im->rgba + i * 4);
        }
        return 0;
    }
    if (npix < count || npal % (uint32_t)bpp != 0) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        if ((size_t)pix[i] * (size_t)bpp >= npal) {
            return -1;
        }
        to_rgba(im->format, pal + (size_t)pix[i] * (size_t)bpp, im->rgba + i * 4);
    }
    return 0;
}

M3GObject *m3g_parse_image2d(M3GLoadCtx *c, M3GReader *r)
{
    M3GImage2D *im = (M3GImage2D *)m3g_calloc_obj(c, sizeof *im, M3G_T_IMAGE2D);
    int mutable_img;
    uint32_t w, h, npal = 0, npix = 0;
    const uint8_t *pal = NULL, *pix = NULL;
    if (!im || m3g_parse_object3d(c, r, &im->o) != 0) {
        return NULL;
    }
    im->format = (uint8_t)m3g_rd_u8(r);
    mutable_img = m3g_rd_bool(r);
    w = m3g_rd_u32(r);
    h = m3g_rd_u32(r);
    if (r->err || bytes_per_pixel(im->format) == 0 || w == 0 || h == 0 || w > 4096 || h > 4096) {
        return NULL;
    }
    im->width = (int)w;
    im->height = (int)h;
    im->rgba = (uint8_t *)malloc((size_t)w * h * 4);
    if (!im->rgba) {
        return NULL;
    }
    memset(im->rgba, 255, (size_t)w * h * 4);
    if (mutable_img) {
        return &im->o;
    }
    npal = m3g_rd_u32(r);
    if (npal > r->n - r->pos) return NULL;
    pal = r->p + r->pos;
    r->pos += npal;
    npix = m3g_rd_u32(r);
    if (npix > r->n - r->pos) return NULL;
    pix = r->p + r->pos;
    r->pos += npix;
    return (r->err || decode_pixels(im, pal, npal, pix, npix) != 0) ? NULL : &im->o;
}

M3GObject *m3g_parse_texture2d(M3GLoadCtx *c, M3GReader *r)
{
    M3GTexture2D *t = (M3GTexture2D *)m3g_calloc_obj(c, sizeof *t, M3G_T_TEXTURE2D);
    int i;
    if (!t || m3g_parse_object3d(c, r, &t->o) != 0 || m3g_parse_xform(r, &t->xf) != 0) {
        return NULL;
    }
    t->image = (M3GImage2D *)m3g_rd_ref(c, r, M3G_T_IMAGE2D);
    for (i = 0; i < 3; i++) t->blend_color[i] = (uint8_t)m3g_rd_u8(r);
    t->blending = (uint8_t)m3g_rd_u8(r);
    t->wrap_s = (uint8_t)m3g_rd_u8(r);
    t->wrap_t = (uint8_t)m3g_rd_u8(r);
    t->level_filter = (uint8_t)m3g_rd_u8(r);
    t->image_filter = (uint8_t)m3g_rd_u8(r);
    return (r->err || !t->image) ? NULL : &t->o;
}

M3GObject *m3g_parse_appearance(M3GLoadCtx *c, M3GReader *r)
{
    M3GAppearance *a = (M3GAppearance *)m3g_calloc_obj(c, sizeof *a, M3G_T_APPEARANCE);
    uint32_t i;
    if (!a || m3g_parse_object3d(c, r, &a->o) != 0) {
        return NULL;
    }
    a->layer = (int8_t)m3g_rd_u8(r);
    a->compositing = (M3GCompositing *)m3g_rd_ref(c, r, M3G_T_COMPOSITING);
    a->fog = (M3GFog *)m3g_rd_ref(c, r, M3G_T_FOG);
    a->polygon = (M3GPolygonMode *)m3g_rd_ref(c, r, M3G_T_POLYGON);
    a->material = (M3GMaterial *)m3g_rd_ref(c, r, M3G_T_MATERIAL);
    a->ntex = m3g_rd_u32(r);
    if (r->err || a->ntex > (r->n - r->pos) / 4) {
        return NULL;
    }
    a->tex = (M3GTexture2D **)calloc(a->ntex + 1, sizeof *a->tex);
    for (i = 0; a->tex && i < a->ntex; i++) {
        a->tex[i] = (M3GTexture2D *)m3g_rd_ref(c, r, M3G_T_TEXTURE2D);
    }
    return (r->err || !a->tex) ? NULL : &a->o;
}

M3GObject *m3g_parse_compositing(M3GLoadCtx *c, M3GReader *r)
{
    M3GCompositing *m = (M3GCompositing *)m3g_calloc_obj(c, sizeof *m, M3G_T_COMPOSITING);
    if (!m || m3g_parse_object3d(c, r, &m->o) != 0) {
        return NULL;
    }
    m->depth_test = (uint8_t)m3g_rd_bool(r);
    m->depth_write = (uint8_t)m3g_rd_bool(r);
    m->color_write = (uint8_t)m3g_rd_bool(r);
    m->alpha_write = (uint8_t)m3g_rd_bool(r);
    m->blending = (uint8_t)m3g_rd_u8(r);
    m->alpha_threshold = (uint8_t)m3g_rd_u8(r);
    m->depth_offset_factor = m3g_rd_f32(r);
    m->depth_offset_units = m3g_rd_f32(r);
    return r->err ? NULL : &m->o;
}

M3GObject *m3g_parse_polygon(M3GLoadCtx *c, M3GReader *r)
{
    M3GPolygonMode *p = (M3GPolygonMode *)m3g_calloc_obj(c, sizeof *p, M3G_T_POLYGON);
    if (!p || m3g_parse_object3d(c, r, &p->o) != 0) {
        return NULL;
    }
    p->culling = (uint8_t)m3g_rd_u8(r);
    p->shading = (uint8_t)m3g_rd_u8(r);
    p->winding = (uint8_t)m3g_rd_u8(r);
    p->two_sided = (uint8_t)m3g_rd_bool(r);
    p->local_camera = (uint8_t)m3g_rd_bool(r);
    p->perspective_correction = (uint8_t)m3g_rd_bool(r);
    return r->err ? NULL : &p->o;
}

M3GObject *m3g_parse_material(M3GLoadCtx *c, M3GReader *r)
{
    M3GMaterial *m = (M3GMaterial *)m3g_calloc_obj(c, sizeof *m, M3G_T_MATERIAL);
    int i;
    if (!m || m3g_parse_object3d(c, r, &m->o) != 0) {
        return NULL;
    }
    for (i = 0; i < 3; i++) m->ambient[i] = (uint8_t)m3g_rd_u8(r);
    for (i = 0; i < 4; i++) m->diffuse[i] = (uint8_t)m3g_rd_u8(r);
    for (i = 0; i < 3; i++) m->emissive[i] = (uint8_t)m3g_rd_u8(r);
    for (i = 0; i < 3; i++) m->specular[i] = (uint8_t)m3g_rd_u8(r);
    m->shininess = m3g_rd_f32(r);
    m->vertex_color_tracking = (uint8_t)m3g_rd_bool(r);
    return r->err ? NULL : &m->o;
}

M3GObject *m3g_parse_fog(M3GLoadCtx *c, M3GReader *r)
{
    M3GFog *f = (M3GFog *)m3g_calloc_obj(c, sizeof *f, M3G_T_FOG);
    int i;
    if (!f || m3g_parse_object3d(c, r, &f->o) != 0) {
        return NULL;
    }
    for (i = 0; i < 3; i++) f->color[i] = (uint8_t)m3g_rd_u8(r);
    f->mode = (uint8_t)m3g_rd_u8(r);
    if (f->mode == M3G_FOG_EXPONENTIAL) {
        f->density = m3g_rd_f32(r);
    } else if (f->mode == M3G_FOG_LINEAR) {
        f->near_d = m3g_rd_f32(r);
        f->far_d = m3g_rd_f32(r);
    } else {
        return NULL;
    }
    return r->err ? NULL : &f->o;
}
