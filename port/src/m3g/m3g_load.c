/*
 * m3g_load.c - reads an M3G (JSR-184 version 1.0) file: identifier, sections, object chunks.
 *
 * Source: JSR-184 v1.1 file format specification, chapters 3 to 10 (identifier, section structure with the
 * zlib/uncompressed schemes and the Adler-32 checksum, object chunks, header object, object indexing rules).
 * Status: certain. The per-class data layouts are in m3g_parse_*.c.
 */
#include <stdarg.h>

#include "m3g.h"
#include "m3g_inflate.h"
#include "m3g_internal.h"

static const uint8_t kIdentifier[12] = {0xAB, 0x4A, 0x53, 0x52, 0x31, 0x38, 0x34, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};

/* Parser for each object type (chunk type -> function). NULL entries are unknown types (an error). */
static const M3GParseFn kParsers[23] = {
    NULL,                       /* 0 header, handled separately */
    m3g_parse_generic,          /* 1 AnimationController */
    m3g_parse_generic,          /* 2 AnimationTrack */
    m3g_parse_appearance,       /* 3 */
    m3g_parse_background,       /* 4 */
    m3g_parse_camera,           /* 5 */
    m3g_parse_compositing,      /* 6 */
    m3g_parse_fog,              /* 7 */
    m3g_parse_polygon,          /* 8 */
    m3g_parse_group,            /* 9 */
    m3g_parse_image2d,          /* 10 */
    m3g_parse_strip_array,      /* 11 */
    m3g_parse_light,            /* 12 */
    m3g_parse_material,         /* 13 */
    m3g_parse_mesh,             /* 14 */
    m3g_parse_skipped_node,     /* 15 MorphingMesh */
    m3g_parse_skipped_node,     /* 16 SkinnedMesh */
    m3g_parse_texture2d,        /* 17 */
    m3g_parse_skipped_node,     /* 18 Sprite */
    m3g_parse_generic,          /* 19 KeyframeSequence */
    m3g_parse_vertex_array,     /* 20 */
    m3g_parse_vertex_buffer,    /* 21 */
    m3g_parse_world             /* 22 */
};

/* Types whose data is read to the last byte (so a leftover is a format error); the others are skipped by length. */
static int fully_parsed(int type)
{
    return !(type == M3G_T_ANIM_CONTROLLER || type == M3G_T_ANIM_TRACK || type == M3G_T_KEYFRAMES ||
             type == M3G_T_MORPHING || type == M3G_T_SKINNED || type == M3G_T_SPRITE);
}

int m3g_fail(M3GLoadCtx *c, const char *fmt, ...)
{
    va_list ap;
    if (c->err[0] == 0) {
        va_start(ap, fmt);
        vsnprintf(c->err, sizeof c->err, fmt, ap);
        va_end(ap);
    }
    return -1;
}

static uint32_t le32(const uint8_t *p)
{
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int grow(M3GLoadCtx *c)
{
    if (c->count + 2 >= c->cap) {
        uint32_t ncap = c->cap ? c->cap * 2 : 512;
        M3GObject **o = (M3GObject **)realloc(c->objs, ncap * sizeof *o);
        uint8_t *rf = (uint8_t *)realloc(c->referenced, ncap);
        if (!o || !rf) {
            return m3g_fail(c, "out of memory");
        }
        memset(o + c->cap, 0, (ncap - c->cap) * sizeof *o);
        memset(rf + c->cap, 0, ncap - c->cap);
        c->objs = o;
        c->referenced = rf;
        c->cap = ncap;
    }
    return 0;
}

void *m3g_calloc_obj(M3GLoadCtx *c, size_t size, int type)
{
    M3GObject *o = (M3GObject *)calloc(1, size);
    if (!o) {
        m3g_fail(c, "out of memory");
        return NULL;
    }
    o->type = (uint8_t)type;
    o->index = c->cur;
    c->objs[c->cur] = o;
    return o;
}

M3GObject *m3g_rd_ref(M3GLoadCtx *c, M3GReader *r, int want)
{
    uint32_t idx = m3g_rd_u32(r);
    M3GObject *o;
    if (idx == 0) {
        return NULL;
    }
    if (idx >= c->cur || !(o = c->objs[idx])) {
        m3g_fail(c, "object %u: bad reference %u", c->cur, idx);
        r->err = 1;
        return NULL;
    }
    if (want >= 0 && o->type != want) {
        m3g_fail(c, "object %u: reference %u has type %d, expected %d", c->cur, idx, o->type, want);
        r->err = 1;
        return NULL;
    }
    c->referenced[idx] = 1;
    return o;
}

static int parse_header(M3GLoadCtx *c, M3GReader *r, size_t file_size)
{
    M3GFile *f = c->file;
    M3GObject *h;
    uint32_t total;
    size_t i = 0;
    f->version[0] = (uint8_t)m3g_rd_u8(r);
    f->version[1] = (uint8_t)m3g_rd_u8(r);
    m3g_rd_bool(r);
    total = m3g_rd_u32(r);
    m3g_rd_u32(r);
    while (!r->err && r->pos < r->n && r->p[r->pos] != 0) {
        if (i + 1 < sizeof f->authoring) {
            f->authoring[i++] = (char)r->p[r->pos];
        }
        r->pos++;
    }
    m3g_rd_u8(r);
    if (r->err || r->pos != r->n) {
        return m3g_fail(c, "bad header object");
    }
    if (f->version[0] != 1 || f->version[1] > 1) {
        return m3g_fail(c, "unsupported M3G version %d.%d", f->version[0], f->version[1]);
    }
    if (total != file_size) {
        return m3g_fail(c, "header says %u bytes, file has %u", total, (unsigned)file_size);
    }
    h = m3g_calloc_obj(c, sizeof *h, M3G_T_HEADER);
    return h ? 0 : -1;
}

static int parse_chunks(M3GLoadCtx *c, const uint8_t *p, size_t n, int section, size_t file_size)
{
    size_t pos = 0;
    while (pos < n) {
        M3GReader r;
        uint32_t type, len;
        if (pos + 5 > n) {
            return m3g_fail(c, "truncated object chunk");
        }
        type = p[pos];
        len = le32(p + pos + 1);
        pos += 5;
        if (len > n - pos) {
            return m3g_fail(c, "object chunk longer than its section");
        }
        if (grow(c) != 0) {
            return -1;
        }
        c->cur = c->count + 1;
        memset(&r, 0, sizeof r);
        r.p = p + pos;
        r.n = len;
        if (type == M3G_T_HEADER && section == 0 && c->count == 0) {
            if (parse_header(c, &r, file_size) != 0) {
                return -1;
            }
        } else if (type >= 1 && type <= 22 && section != 0) {
            M3GObject *o;
            c->chunk_type = type;
            o = kParsers[type](c, &r);
            if (!o || r.err || (fully_parsed((int)type) && r.pos != r.n)) {
                return m3g_fail(c, "object %u (type %u): bad data", c->cur, type);
            }
        } else {
            return m3g_fail(c, "object %u: unsupported type %u (external references are not supported)", c->cur, type);
        }
        c->count = c->cur;
        pos += len;
    }
    return 0;
}

static int parse_section(M3GLoadCtx *c, const uint8_t *file, size_t size, size_t *pos, int section)
{
    const uint8_t *s = file + *pos;
    uint32_t total, ulen;
    uint8_t *buf = NULL;
    int rc;
    if (size - *pos < 13) {
        return m3g_fail(c, "truncated section header");
    }
    total = le32(s + 1);
    ulen = le32(s + 5);
    if (total < 13 || total > size - *pos) {
        return m3g_fail(c, "bad section length");
    }
    if (m3g_adler32(1, s, total - 4) != le32(s + total - 4)) {
        return m3g_fail(c, "section %d: bad Adler-32 checksum", section);
    }
    if (s[0] == 0) {
        if (ulen != total - 13) {
            return m3g_fail(c, "section %d: length mismatch", section);
        }
        rc = parse_chunks(c, s + 9, ulen, section, size);
    } else if (s[0] == 1) {
        buf = (uint8_t *)malloc(ulen ? ulen : 1);
        if (!buf || m3g_zlib_decompress(s + 9, total - 13, buf, ulen) != 0) {
            free(buf);
            return m3g_fail(c, "section %d: bad zlib data", section);
        }
        rc = parse_chunks(c, buf, ulen, section, size);
        free(buf);
    } else {
        return m3g_fail(c, "section %d: unknown compression scheme %d", section, s[0]);
    }
    *pos += total;
    return rc;
}

static void collect_roots(M3GLoadCtx *c)
{
    M3GFile *f = c->file;
    uint32_t i;
    f->roots = (M3GObject **)calloc(c->count + 1, sizeof *f->roots);
    for (i = 2; f->roots && i <= c->count; i++) {
        if (!c->referenced[i]) {
            f->roots[f->nroots++] = c->objs[i];
        }
    }
}

int m3g_load(const uint8_t *data, size_t size, M3GFile **out, char *err, size_t errsz)
{
    M3GLoadCtx c;
    size_t pos = 12;
    int section = 0, rc = 0;
    memset(&c, 0, sizeof c);
    c.file = (M3GFile *)calloc(1, sizeof *c.file);
    *out = NULL;
    if (!c.file) {
        return -1;
    }
    if (size < 12 + 13 || memcmp(data, kIdentifier, 12) != 0) {
        rc = m3g_fail(&c, "not an M3G file (bad identifier)");
    }
    while (rc == 0 && pos < size) {
        rc = parse_section(&c, data, size, &pos, section++);
    }
    if (rc == 0 && c.count < 2) {
        rc = m3g_fail(&c, "file has no objects");
    }
    c.file->count = c.count;
    c.file->objs = c.objs;
    if (rc == 0) {
        collect_roots(&c);
        *out = c.file;
    } else {
        c.file->count = c.cur;
        m3g_file_free(c.file);
        if (err && errsz) {
            snprintf(err, errsz, "%s", c.err);
        }
    }
    free(c.referenced);
    return rc;
}
