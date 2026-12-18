/*
 * m3g_types.h - object model of the M3G (JSR-184) module.
 *
 * What:   plain C structs for the objects of an M3G file and the constants of the JSR-184 API.
 * Source: JSR-184 v1.1 specification (file format, chapter 11/12; javadoc constant values).
 * Status: certain (field order and constant values come from the specification).
 *
 * Every object struct starts with M3GObject (or with M3GNode, which starts with M3GObject), so a pointer to any of
 * them can be cast to M3GObject*. Objects are owned by the M3GFile that loaded them.
 */
#ifndef M3G_TYPES_H
#define M3G_TYPES_H

#include <stddef.h>
#include <stdint.h>

#include "m3g_math.h"

/* Object type numbers of the file format (section 12). */
enum {
    M3G_T_HEADER = 0, M3G_T_ANIM_CONTROLLER = 1, M3G_T_ANIM_TRACK = 2, M3G_T_APPEARANCE = 3, M3G_T_BACKGROUND = 4,
    M3G_T_CAMERA = 5, M3G_T_COMPOSITING = 6, M3G_T_FOG = 7, M3G_T_POLYGON = 8, M3G_T_GROUP = 9, M3G_T_IMAGE2D = 10,
    M3G_T_STRIP_ARRAY = 11, M3G_T_LIGHT = 12, M3G_T_MATERIAL = 13, M3G_T_MESH = 14, M3G_T_MORPHING = 15,
    M3G_T_SKINNED = 16, M3G_T_TEXTURE2D = 17, M3G_T_SPRITE = 18, M3G_T_KEYFRAMES = 19, M3G_T_VERTEX_ARRAY = 20,
    M3G_T_VERTEX_BUFFER = 21, M3G_T_WORLD = 22, M3G_T_EXTERNAL = 255
};

/* Constants (javadoc "constant values"). */
enum {
    M3G_PROJ_GENERIC = 48, M3G_PROJ_PARALLEL = 49, M3G_PROJ_PERSPECTIVE = 50,
    M3G_BLEND_ALPHA = 64, M3G_BLEND_ALPHA_ADD = 65, M3G_BLEND_MODULATE = 66, M3G_BLEND_MODULATE_X2 = 67,
    M3G_BLEND_REPLACE = 68,
    M3G_CULL_BACK = 160, M3G_CULL_FRONT = 161, M3G_CULL_NONE = 162,
    M3G_SHADE_FLAT = 164, M3G_SHADE_SMOOTH = 165, M3G_WINDING_CCW = 168, M3G_WINDING_CW = 169,
    M3G_FILTER_BASE_LEVEL = 208, M3G_FILTER_LINEAR = 209, M3G_FILTER_NEAREST = 210,
    M3G_FUNC_ADD = 224, M3G_FUNC_BLEND = 225, M3G_FUNC_DECAL = 226, M3G_FUNC_MODULATE = 227, M3G_FUNC_REPLACE = 228,
    M3G_WRAP_CLAMP = 240, M3G_WRAP_REPEAT = 241,
    M3G_IMG_ALPHA = 96, M3G_IMG_LUMINANCE = 97, M3G_IMG_LUMINANCE_ALPHA = 98, M3G_IMG_RGB = 99, M3G_IMG_RGBA = 100,
    M3G_FOG_EXPONENTIAL = 80, M3G_FOG_LINEAR = 81,
    M3G_BG_BORDER = 32, M3G_BG_REPEAT = 33
};

#define M3G_MAX_TEXCOORDS 4

typedef struct M3GObject {
    uint8_t type;       /* M3G_T_* */
    uint32_t index;     /* position in the file (1-based); 0 for objects created by the API */
    uint32_t user_id;
    uint32_t mark;      /* scratch for graph walks */
} M3GObject;

/* Transformable data: components T, R, S and a general matrix M (composite = T R S M). */
typedef struct M3GXform {
    float translation[3], scale[3], angle, axis[3];
    int has_general;
    M3GMatrix general;
} M3GXform;

typedef struct M3GImage2D {
    M3GObject o;
    uint8_t format;         /* M3G_IMG_* */
    int width, height;
    uint8_t *rgba;          /* decoded pixels, width*height*4; missing components are 255 */
    void *gpu;              /* renderer cache (owned by the renderer module) */
    void (*gpu_free)(void *gpu);
} M3GImage2D;

typedef struct M3GTexture2D {
    M3GObject o;
    M3GXform xf;
    M3GImage2D *image;
    uint8_t blend_color[3];
    uint8_t blending, wrap_s, wrap_t, level_filter, image_filter;
} M3GTexture2D;

typedef struct M3GCompositing {
    M3GObject o;
    uint8_t depth_test, depth_write, color_write, alpha_write, blending, alpha_threshold;
    float depth_offset_factor, depth_offset_units;
} M3GCompositing;

typedef struct M3GPolygonMode {
    M3GObject o;
    uint8_t culling, shading, winding, two_sided, local_camera, perspective_correction;
} M3GPolygonMode;

typedef struct M3GMaterial {
    M3GObject o;
    uint8_t ambient[3], diffuse[4], emissive[3], specular[3];
    float shininess;
    uint8_t vertex_color_tracking;
} M3GMaterial;

typedef struct M3GFog {
    M3GObject o;
    uint8_t color[3], mode;
    float density, near_d, far_d;
} M3GFog;

typedef struct M3GAppearance {
    M3GObject o;
    int8_t layer;
    M3GCompositing *compositing;
    M3GFog *fog;
    M3GPolygonMode *polygon;
    M3GMaterial *material;
    uint32_t ntex;
    M3GTexture2D **tex;
} M3GAppearance;

typedef struct M3GVertexArray {
    M3GObject o;
    uint8_t comp_size;      /* bytes per component: 1 or 2 */
    uint8_t comp_count;     /* 2, 3 or 4 */
    uint32_t count;         /* vertices */
    int16_t *data;          /* count * comp_count values, 8-bit components sign-extended */
} M3GVertexArray;

typedef struct M3GTexCoords {
    M3GVertexArray *array;
    float bias[3], scale;
} M3GTexCoords;

typedef struct M3GVertexBuffer {
    M3GObject o;
    uint8_t default_color[4];       /* RGBA */
    M3GVertexArray *positions;
    float pos_bias[3], pos_scale;
    M3GVertexArray *normals, *colors;
    uint32_t ntex;
    M3GTexCoords tex[M3G_MAX_TEXCOORDS];
} M3GVertexBuffer;

typedef struct M3GStripArray {
    M3GObject o;
    uint32_t nindices;
    uint32_t *indices;      /* implicit encodings are expanded at load time */
    uint32_t nstrips;
    uint32_t *strip_len;
} M3GStripArray;

typedef struct M3GNode {
    M3GObject o;
    M3GXform xf;
    uint8_t enable_render, enable_pick, alpha_factor;
    uint32_t scope;
    struct M3GNode *parent;
} M3GNode;

typedef struct M3GGroup {
    M3GNode n;
    uint32_t nchildren;
    M3GNode **children;
} M3GGroup;

typedef struct M3GCamera {
    M3GNode n;
    uint8_t proj_type;
    M3GMatrix proj;                 /* used when proj_type == M3G_PROJ_GENERIC */
    float fovy, aspect, near_d, far_d;
} M3GCamera;

typedef struct M3GBackground {
    M3GObject o;
    uint8_t color[4];               /* RGBA */
    M3GImage2D *image;
    uint8_t mode_x, mode_y;
    int32_t crop[4];
    uint8_t depth_clear, color_clear;
} M3GBackground;

typedef struct M3GWorld {
    M3GGroup g;
    M3GCamera *active_camera;
    M3GBackground *background;
} M3GWorld;

typedef struct M3GSubmesh {
    M3GStripArray *indices;
    M3GAppearance *appearance;
} M3GSubmesh;

typedef struct M3GMesh {
    M3GNode n;
    M3GVertexBuffer *vb;
    uint32_t nsub;
    M3GSubmesh *sub;
} M3GMesh;

typedef struct M3GLight {
    M3GNode n;
    float attenuation[3];
    uint8_t color[3], mode;
    float intensity, spot_angle, spot_exponent;
} M3GLight;

/* A loaded file: every object in file order (index 1 is the header) and the root-level objects. */
typedef struct M3GFile {
    uint32_t count;
    M3GObject **objs;       /* objs[i] for index i; objs[0] is NULL */
    uint32_t nroots;
    M3GObject **roots;
    uint8_t version[2];
    char authoring[256];
} M3GFile;

#endif
