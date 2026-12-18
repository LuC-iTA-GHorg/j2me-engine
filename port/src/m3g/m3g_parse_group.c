/*
 * m3g_parse_group.c - Group, World and the objects that are read but not interpreted
 * (AnimationController/Track, KeyframeSequence, Sprite, MorphingMesh, SkinnedMesh).
 *
 * Source: JSR-184 v1.1 file format specification, sections 11.9 (Group) and 11.30 (World), and the common
 * Object3D/Node data. Skipped objects keep their index, type and user id so references to them stay valid.
 * Status: certain.
 */
#include "m3g_internal.h"

static int is_node_type(int type)
{
    return type == M3G_T_CAMERA || type == M3G_T_GROUP || type == M3G_T_LIGHT || type == M3G_T_MESH ||
           type == M3G_T_MORPHING || type == M3G_T_SKINNED || type == M3G_T_SPRITE;
}

M3GObject *m3g_parse_generic(M3GLoadCtx *c, M3GReader *r)
{
    M3GObject *o = (M3GObject *)m3g_calloc_obj(c, sizeof *o, c->chunk_type);
    if (!o || m3g_parse_object3d(c, r, o) != 0) {
        return NULL;
    }
    r->pos = r->n;
    return o;
}

M3GObject *m3g_parse_skipped_node(M3GLoadCtx *c, M3GReader *r)
{
    M3GNode *n = (M3GNode *)m3g_calloc_obj(c, sizeof *n, c->chunk_type);
    if (!n || m3g_parse_node(c, r, n) != 0) {
        return NULL;
    }
    r->pos = r->n;
    return &n->o;
}

/* Group data of an object of the given size and type (a World is a Group plus two references). */
static M3GGroup *parse_group_as(M3GLoadCtx *c, M3GReader *r, size_t size, int type)
{
    M3GGroup *g = (M3GGroup *)m3g_calloc_obj(c, size, type);
    uint32_t i;
    if (!g || m3g_parse_node(c, r, &g->n) != 0) {
        return NULL;
    }
    g->nchildren = m3g_rd_u32(r);
    if (g->nchildren > (r->n - r->pos) / 4) {
        m3g_fail(c, "object %u: too many children", c->cur);
        return NULL;
    }
    g->children = (M3GNode **)calloc(g->nchildren + 1, sizeof *g->children);
    for (i = 0; g->children && i < g->nchildren; i++) {
        M3GObject *ch = m3g_rd_ref(c, r, -1);
        if (!ch || !is_node_type(ch->type)) {
            m3g_fail(c, "object %u: child %u is not a node", c->cur, i);
            return NULL;
        }
        g->children[i] = (M3GNode *)ch;
        g->children[i]->parent = &g->n;
    }
    return g->children ? g : NULL;
}

M3GObject *m3g_parse_group(M3GLoadCtx *c, M3GReader *r)
{
    M3GGroup *g = parse_group_as(c, r, sizeof *g, M3G_T_GROUP);
    return g ? &g->n.o : NULL;
}

M3GObject *m3g_parse_world(M3GLoadCtx *c, M3GReader *r)
{
    M3GWorld *w = (M3GWorld *)parse_group_as(c, r, sizeof *w, M3G_T_WORLD);
    if (!w) {
        return NULL;
    }
    w->active_camera = (M3GCamera *)m3g_rd_ref(c, r, M3G_T_CAMERA);
    w->background = (M3GBackground *)m3g_rd_ref(c, r, M3G_T_BACKGROUND);
    return r->err ? NULL : &w->g.n.o;
}
