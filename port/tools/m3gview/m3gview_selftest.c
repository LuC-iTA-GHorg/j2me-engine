/*
 * m3gview_selftest.c - checks the parts of the loader the game's file does not exercise.
 *
 * The game's M3G file is uncompressed (compression scheme 0). The test rewrites its object section as a zlib section
 * (scheme 1), loads both and compares them; it also checks the matrix inverse. Dynamic Huffman codes are
 * covered by the PNG decoder (the HD texture files are real deflate streams).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bytes.h"
#include "m3g_zlib.h"
#include "m3gview.h"
#include "m3g_renderer.h"

/* Rebuilds `data` with its last section (the scene objects) compressed as a zlib section. The size and checksum fields of
 * the header section are patched to match the new file size. NULL if the sections do not fill the file or memory runs out. */
static uint8_t *recompress(const uint8_t *data, size_t size, size_t *out_size)
{
    size_t pos = 12, last = 0, zlen = 0, new_total, s0;
    uint32_t ulen;
    uint8_t *z, *out;
    while (pos < size) {
        uint32_t len = size - pos >= 13 ? rd_le32(data + pos + 1) : 0; /* scheme, two sizes and a checksum at least */
        if (len < 13 || len > size - pos) return NULL;
        last = pos;
        pos += len;
    }
    if (last < 33) return NULL; /* one section only, or a header too short for the total size */
    ulen = rd_le32(data + last + 5);
    if (ulen != pos - last - 13) return NULL; /* already compressed */
    z = m3g_zlib_compress(data + last + 9, ulen, &zlen);
    if (!z) return NULL;
    new_total = 13 + zlen;
    out = (uint8_t *)malloc(last + new_total);
    if (!out) {
        free(z);
        return NULL;
    }
    memcpy(out, data, last);
    out[last] = 1;
    wr_le32(out + last + 1, (uint32_t)new_total);
    wr_le32(out + last + 5, ulen);
    memcpy(out + last + 9, z, zlen);
    wr_le32(out + last + new_total - 4, m3g_adler32(1, out + last, new_total - 4));
    s0 = rd_le32(out + 13);                                   /* header section: total file size at offset 29 */
    wr_le32(out + 29, (uint32_t)(last + new_total));
    wr_le32(out + 12 + s0 - 4, m3g_adler32(1, out + 12, s0 - 4));
    *out_size = last + new_total;
    free(z);
    return out;
}

static int check_inverse(void)
{
    M3GMatrix a, b, c;
    int i;
    m3g_mat_identity(&a);
    m3g_mat_post_translate(&a, 3.0f, -2.0f, 7.0f);
    m3g_mat_post_rotate(&a, 33.0f, 0.3f, 0.8f, -0.5f);
    m3g_mat_post_scale(&a, 2.0f, 0.5f, 3.0f);
    b = a;
    if (!m3g_mat_invert(&b)) return 1;
    m3g_mat_mul(&c, &a, &b);
    for (i = 0; i < 16; i++) {
        if (fabsf(c.m[i] - ((i % 5 == 0) ? 1.0f : 0.0f)) > 1e-4f) return 1;
    }
    return 0;
}

/* Two triangles that share an edge crossing the plane x = w must get the very same clipped point on it, or a crack
 * opens between them on the screen (both walk the edge, in opposite directions). 1000 pseudo-random edges. */
static float rnd(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return (float)(*s >> 8) / 16777216.0f;
}

static int seam_case(uint32_t *s)
{
    M3GVert t1[3], t2[3], o1[M3G_POLY_MAX], o2[M3G_POLY_MAX];
    int n1, n2, i, j, found = 0;
    memset(t1, 0, sizeof t1);
    memset(t2, 0, sizeof t2);
    for (i = 0; i < 3; i++) {
        t1[i].clip[0] = i == 1 ? 2.0f + 3.0f * rnd(s) : -0.9f + 1.4f * rnd(s); /* vertex 1 beyond x = w */
        t1[i].clip[1] = rnd(s) - 0.5f;
        t1[i].clip[2] = rnd(s) - 0.5f;
        t1[i].clip[3] = 1.0f + 0.5f * rnd(s);
    }
    t2[0] = t1[1];      /* the shared edge 0-1, walked as 1-0 by the second triangle */
    t2[1] = t1[0];
    t2[2] = t1[2];
    t2[2].clip[1] = -t2[2].clip[1] - 0.6f;
    n1 = m3g_clip_polygon(t1, 3, o1);
    n2 = m3g_clip_polygon(t2, 3, o2);
    for (i = 0; i < n1; i++) {
        for (j = 0; j < n2; j++) {
            found += !memcmp(o1[i].clip, o2[j].clip, sizeof o1[i].clip);
        }
    }
    return found >= 2;  /* vertex 0 and the clipped point of the shared edge */
}

static int check_clip_seam(void)
{
    uint32_t s = 12345u;
    int bad = 0;
    for (int k = 0; k < 1000; k++) {
        bad += !seam_case(&s);
    }
    return bad;
}

int selftest(const uint8_t *data, size_t size)
{
    size_t zsize = 0;
    uint8_t *z = recompress(data, size, &zsize);
    M3GFile *a = NULL, *b = NULL;
    char err[200] = "cannot rebuild the file with a zlib section";
    int rc = 0;
    int seam;
    if (m3g_load(data, size, &a, err, sizeof err) != 0 || !z || m3g_load(z, zsize, &b, err, sizeof err) != 0) {
        printf("selftest: load failed: %s\n", err);
        rc = 1;
    } else if (a->count != b->count || a->nroots != b->nroots) {
        printf("selftest: object counts differ (%u / %u)\n", a->count, b->count);
        rc = 1;
    } else {
        printf("selftest: zlib section (scheme 1) loads %u objects, same as the uncompressed file\n", b->count);
    }
    if (check_inverse()) {
        printf("selftest: matrix inverse FAILED\n");
        rc = 1;
    } else {
        printf("selftest: matrix inverse ok\n");
    }
    seam = check_clip_seam();
    if (seam) {
        printf("selftest: clipped shared edge FAILED in %d of 1000 cases (crack between triangles)\n", seam);
        rc = 1;
    } else {
        printf("selftest: clipped shared edge ok\n");
    }
    m3g_file_free(a);
    m3g_file_free(b);
    free(z);
    return rc;
}
