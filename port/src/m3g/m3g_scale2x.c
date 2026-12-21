/*
 * m3g_scale2x.c - Scale2x (AdvMAME2x) enlargement of RGBA images, used for the HD textures and images; applied
 * twice it gives the 4x enlargement of Scale4x (AdvMAME4x).
 *
 * Source: the Scale2x algorithm (Andrea Mazzoleni, AdvanceMAME): each pixel becomes 2x2 pixels, copying a
 * neighbor when two perpendicular neighbors agree and differ from the opposite ones. Edges repeat the border pixel.
 * Status: certain (output checked byte for byte against reference Scale2x files).
 */
#include <stdlib.h>
#include <string.h>

#include "m3g.h"

static uint32_t px(const uint8_t *rgba, int w, int h, int x, int y)
{
    uint32_t v;
    x = x < 0 ? 0 : (x >= w ? w - 1 : x);
    y = y < 0 ? 0 : (y >= h ? h - 1 : y);
    memcpy(&v, rgba + ((size_t)y * (size_t)w + (size_t)x) * 4, 4);
    return v;
}

void m3g_scale2x(const uint8_t *rgba, int w, int h, uint8_t *out)
{
    int x, y;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint32_t b = px(rgba, w, h, x, y - 1), d = px(rgba, w, h, x - 1, y), e = px(rgba, w, h, x, y);
            uint32_t f = px(rgba, w, h, x + 1, y), hh = px(rgba, w, h, x, y + 1);
            uint32_t o[4];
            o[0] = (d == b && b != f && d != hh) ? d : e;
            o[1] = (b == f && b != d && f != hh) ? f : e;
            o[2] = (d == hh && d != b && hh != f) ? d : e;
            o[3] = (hh == f && d != hh && b != f) ? f : e;
            memcpy(out + ((size_t)(2 * y) * (size_t)(2 * w) + (size_t)(2 * x)) * 4, &o[0], 4);
            memcpy(out + ((size_t)(2 * y) * (size_t)(2 * w) + (size_t)(2 * x + 1)) * 4, &o[1], 4);
            memcpy(out + ((size_t)(2 * y + 1) * (size_t)(2 * w) + (size_t)(2 * x)) * 4, &o[2], 4);
            memcpy(out + ((size_t)(2 * y + 1) * (size_t)(2 * w) + (size_t)(2 * x + 1)) * 4, &o[3], 4);
        }
    }
}

uint8_t *m3g_scale_times(const uint8_t *rgba, int w, int h, int factor)
{
    uint8_t *cur = (uint8_t *)malloc((size_t)w * (size_t)h * 4), *next;
    if (!cur) {
        return NULL;
    }
    memcpy(cur, rgba, (size_t)w * (size_t)h * 4);
    for (; factor > 1; factor /= 2, w *= 2, h *= 2) {
        next = (uint8_t *)malloc((size_t)w * (size_t)h * 16);
        if (next) {
            m3g_scale2x(cur, w, h, next);
        }
        free(cur);
        if (!next) {
            return NULL;
        }
        cur = next;
    }
    return cur;
}
