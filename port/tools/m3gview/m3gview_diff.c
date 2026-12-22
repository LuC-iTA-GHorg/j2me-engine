/*
 * m3gview_diff.c - compares two PNG images (same size) and writes A | B | difference (x4) side by side.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m3g_png.h"
#include "m3gview.h"

int save_png(const char *path, const uint8_t *rgba, int w, int h)
{
    if (rgba && m3g_png_write(path, rgba, w, h) == 0) return 0;
    fprintf(stderr, "m3gview: cannot write %s\n", path);
    return 1;
}

int diff_images(const char *a_path, const char *b_path, const char *out_png)
{
    int aw, ah, bw, bh, x, y, rc, big = 0, any = 0;
    uint8_t *a = m3g_png_load_file(a_path, &aw, &ah), *b = m3g_png_load_file(b_path, &bw, &bh), *out;
    double sum = 0.0;
    if (!a || !b || aw != bw || ah != bh) {
        fprintf(stderr, "m3gview: cannot compare %s and %s (missing or different sizes)\n", a_path, b_path);
        free(a);
        free(b);
        return 1;
    }
    out = (uint8_t *)calloc((size_t)aw * 3 * (size_t)ah * 4, 1);
    if (!out) {
        fprintf(stderr, "m3gview: out of memory\n");
        free(a);
        free(b);
        return 1;
    }
    for (y = 0; y < ah; y++) {
        for (x = 0; x < aw; x++) {
            const uint8_t *pa = a + ((size_t)y * (size_t)aw + (size_t)x) * 4, *pb = b + ((size_t)y * (size_t)aw + (size_t)x) * 4;
            uint8_t *row = out + (size_t)y * (size_t)aw * 12;
            int k, d, dmax = 0;
            for (k = 0; k < 3; k++) {
                d = abs(pa[k] - pb[k]);
                sum += d;
                if (d > dmax) dmax = d;
                row[(size_t)x * 4 + (size_t)k] = pa[k];
                row[((size_t)aw + (size_t)x) * 4 + (size_t)k] = pb[k];
                row[((size_t)aw * 2 + (size_t)x) * 4 + (size_t)k] = (uint8_t)(d * 4 > 255 ? 255 : d * 4);
            }
            row[(size_t)x * 4 + 3] = row[((size_t)aw + (size_t)x) * 4 + 3] = row[((size_t)aw * 2 + (size_t)x) * 4 + 3] = 255;
            any += dmax > 0;
            big += dmax > 32;
        }
    }
    printf("size %dx%d: mean abs difference %.3f/255, pixels differing %d (%.2f%%), by more than 32: %d (%.2f%%)\n", aw, ah,
           sum / ((double)aw * ah * 3.0), any, 100.0 * any / ((double)aw * ah), big, 100.0 * big / ((double)aw * ah));
    rc = save_png(out_png, out, aw * 3, ah);
    free(a);
    free(b);
    free(out);
    return rc;
}

/* Writes a crop (x, y, w, h) of a PNG enlarged `factor` times with nearest-neighbor sampling. */
int zoom_image(const char *in_png, int cx, int cy, int cw, int ch, int factor, const char *out_png)
{
    int w, h, x, y, rc;
    uint8_t *src = m3g_png_load_file(in_png, &w, &h), *out;
    if (!src || cx < 0 || cy < 0 || cx + cw > w || cy + ch > h || factor < 1) {
        free(src);
        fprintf(stderr, "m3gview: cannot crop %s\n", in_png);
        return 1;
    }
    out = (uint8_t *)malloc((size_t)cw * (size_t)factor * (size_t)ch * (size_t)factor * 4);
    for (y = 0; out && y < ch * factor; y++) {
        for (x = 0; x < cw * factor; x++) {
            memcpy(out + ((size_t)y * (size_t)cw * (size_t)factor + (size_t)x) * 4,
                   src + ((size_t)(cy + y / factor) * (size_t)w + (size_t)(cx + x / factor)) * 4, 4);
        }
    }
    rc = save_png(out_png, out, cw * factor, ch * factor);
    free(src);
    free(out);
    return rc;
}

/* Puts two PNG files of the same height side by side. */
int side_by_side(const char *a_path, const char *b_path, const char *out_png)
{
    int aw, ah, bw, bh, y, rc;
    uint8_t *a = m3g_png_load_file(a_path, &aw, &ah), *b = m3g_png_load_file(b_path, &bw, &bh), *out;
    if (!a || !b || ah != bh) {
        fprintf(stderr, "m3gview: cannot join %s and %s (missing or different heights)\n", a_path, b_path);
        free(a);
        free(b);
        return 1;
    }
    out = (uint8_t *)malloc((size_t)(aw + bw) * (size_t)ah * 4);
    for (y = 0; out && y < ah; y++) {
        memcpy(out + (size_t)y * (size_t)(aw + bw) * 4, a + (size_t)y * (size_t)aw * 4, (size_t)aw * 4);
        memcpy(out + ((size_t)y * (size_t)(aw + bw) + (size_t)aw) * 4, b + (size_t)y * (size_t)bw * 4, (size_t)bw * 4);
    }
    rc = save_png(out_png, out, aw + bw, ah);
    free(a);
    free(b);
    free(out);
    return rc;
}

/* Prints the bounding box of the pixels that differ from the color (r, g, b). */
int bbox_image(const char *png, int r, int g, int b)
{
    int w, h, x, y, x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
    uint8_t *p = m3g_png_load_file(png, &w, &h);
    if (!p) return 1;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            const uint8_t *q = p + ((size_t)y * (size_t)w + (size_t)x) * 4;
            if (q[0] != r || q[1] != g || q[2] != b) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
        }
    }
    printf("%s: x %d..%d (%d) y %d..%d (%d)\n", png, x0, x1, x1 - x0 + 1, y0, y1, y1 - y0 + 1);
    free(p);
    return 0;
}
