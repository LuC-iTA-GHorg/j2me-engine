/*
 * m3g_png.c - PNG decoder (non-interlaced and Adam7) and encoder (stored blocks). See m3g_png.h.
 *
 * Source: PNG specification (ISO/IEC 15948): chunk layout, scanline filters 0-4, Adam7 interlacing, color types and bit depths.
 * Status: certain (decodes the texture files of the target game; written files open in common viewers).
 */
#include "m3g_png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m3g_inflate.h"

typedef struct {
    uint32_t w, h;
    int depth, ctype, channels, interlace;
    uint8_t pal[256][4];
    int npal;
} PngInfo;

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int paeth(int a, int b, int c)
{
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
}

static void unfilter(uint8_t *data, size_t stride, uint32_t h, int bpp)
{
    uint32_t y;
    size_t x;
    for (y = 0; y < h; y++) {
        uint8_t *row = data + y * (stride + 1) + 1;
        const uint8_t *prev = y ? row - (stride + 1) : NULL;
        int f = row[-1];
        for (x = 0; x < stride; x++) {
            int a = x >= (size_t)bpp ? row[x - (size_t)bpp] : 0, b = prev ? prev[x] : 0;
            int c = (prev && x >= (size_t)bpp) ? prev[x - (size_t)bpp] : 0;
            int add = f == 1 ? a : f == 2 ? b : f == 3 ? (a + b) / 2 : f == 4 ? paeth(a, b, c) : 0;
            row[x] = (uint8_t)(row[x] + add);
        }
    }
}

/* Expands one unfiltered scanline of w pixels to 8-bit RGBA. */
static void expand_row(const PngInfo *pi, const uint8_t *row, uint8_t *out, uint32_t w)
{
    uint32_t x;
    for (x = 0; x < w; x++) {
        uint8_t *d = out + x * 4;
        int v[4] = {0, 0, 0, 255}, k;
        if (pi->depth < 8) {
            int perbyte = 8 / pi->depth, shift = 8 - pi->depth * (int)(x % (uint32_t)perbyte + 1);
            int s = (row[x / (uint32_t)perbyte] >> shift) & ((1 << pi->depth) - 1);
            if (pi->ctype == 3) {
                memcpy(d, pi->pal[s < pi->npal ? s : 0], 4);
            } else {
                d[0] = d[1] = d[2] = (uint8_t)(s * 255 / ((1 << pi->depth) - 1));
                d[3] = 255;
            }
            continue;
        }
        for (k = 0; k < pi->channels; k++) {
            v[k] = row[(x * (uint32_t)pi->channels + (uint32_t)k) * (uint32_t)(pi->depth / 8)];
        }
        if (pi->ctype == 3) {
            memcpy(d, pi->pal[v[0] < pi->npal ? v[0] : 0], 4);
        } else if (pi->ctype == 0 || pi->ctype == 4) {
            d[0] = d[1] = d[2] = (uint8_t)v[0];
            d[3] = (uint8_t)(pi->ctype == 4 ? v[1] : 255);
        } else {
            d[0] = (uint8_t)v[0]; d[1] = (uint8_t)v[1]; d[2] = (uint8_t)v[2];
            d[3] = (uint8_t)(pi->ctype == 6 ? v[3] : 255);
        }
    }
}

static int read_chunks(const uint8_t *data, size_t len, PngInfo *pi, uint8_t **idat, size_t *idat_len)
{
    size_t pos = 8;
    *idat = NULL;
    *idat_len = 0;
    while (pos + 12 <= len) {
        uint32_t clen = be32(data + pos);
        const uint8_t *type = data + pos + 4, *body = data + pos + 8;
        if (clen > len - pos - 12) {
            return -1;
        }
        if (!memcmp(type, "IHDR", 4) && clen >= 13) {
            pi->w = be32(body);
            pi->h = be32(body + 4);
            pi->depth = body[8];
            pi->ctype = body[9];
            pi->interlace = body[12];
            if (pi->interlace > 1) return -1;   /* 0 none, 1 Adam7 */
        } else if (!memcmp(type, "PLTE", 4)) {
            uint32_t i;
            for (i = 0; i < clen / 3 && i < 256; i++) {
                pi->pal[i][0] = body[i * 3]; pi->pal[i][1] = body[i * 3 + 1]; pi->pal[i][2] = body[i * 3 + 2];
                pi->pal[i][3] = 255;
            }
            pi->npal = (int)(clen / 3 < 256 ? clen / 3 : 256);
        } else if (!memcmp(type, "tRNS", 4) && pi->ctype == 3) {
            uint32_t i;
            for (i = 0; i < clen && i < 256; i++) pi->pal[i][3] = body[i];
        } else if (!memcmp(type, "IDAT", 4)) {
            uint8_t *n = (uint8_t *)realloc(*idat, *idat_len + clen);
            if (!n) return -1;
            memcpy(n + *idat_len, body, clen);
            *idat = n;
            *idat_len += clen;
        } else if (!memcmp(type, "IEND", 4)) {
            break;
        }
        pos += 12 + clen;
    }
    return *idat ? 0 : -1;
}

/* Passes of the image: 0-6 are the seven reduced images of Adam7 (interlace method 1), each with its own filtered
 * scanlines; 7 is the whole image of a non-interlaced PNG. Columns and rows of pass p start at PASS_X/PASS_Y and
 * step by PASS_DX/PASS_DY. */
static const uint8_t PASS_X[8] = {0, 4, 0, 2, 0, 1, 0, 0}, PASS_Y[8] = {0, 0, 4, 0, 2, 0, 1, 0};
static const uint8_t PASS_DX[8] = {8, 8, 4, 4, 2, 2, 1, 1}, PASS_DY[8] = {8, 8, 8, 4, 4, 2, 2, 1};

/* Size of pass p (0 x 0 when the image is too small for it) and the bytes of one of its scanlines. */
static size_t pass_size(const PngInfo *pi, int p, uint32_t *pw, uint32_t *ph)
{
    *pw = pi->w > PASS_X[p] ? (pi->w - PASS_X[p] + PASS_DX[p] - 1) / PASS_DX[p] : 0;
    *ph = pi->h > PASS_Y[p] ? (pi->h - PASS_Y[p] + PASS_DY[p] - 1) / PASS_DY[p] : 0;
    if (!*pw || !*ph) *pw = *ph = 0;
    return ((size_t)*pw * (size_t)pi->channels * (size_t)pi->depth + 7) / 8;
}

/* Length of the inflated data: every scanline of every pass with its filter byte. */
static size_t raw_length(const PngInfo *pi)
{
    size_t n = 0;
    uint32_t pw, ph;
    int p;
    for (p = pi->interlace ? 0 : 7; p < (pi->interlace ? 7 : 8); p++) {
        size_t stride = pass_size(pi, p, &pw, &ph);
        n += (stride + 1) * ph;
    }
    return n;
}

/* Unfilters and expands the inflated data into out (w*h RGBA). Returns -1 if memory runs out. */
static int place_pixels(const PngInfo *pi, uint8_t *raw, uint8_t *out)
{
    int bpp = pi->depth >= 8 ? pi->channels * (pi->depth / 8) : 1, p;
    uint8_t *line = (uint8_t *)malloc((size_t)pi->w * 4);
    if (!line) return -1;
    for (p = pi->interlace ? 0 : 7; p < (pi->interlace ? 7 : 8); p++) {
        uint32_t pw, ph, y, x;
        size_t stride = pass_size(pi, p, &pw, &ph);
        unfilter(raw, stride, ph, bpp);
        for (y = 0; y < ph; y++) {
            expand_row(pi, raw + y * (stride + 1) + 1, line, pw);
            for (x = 0; x < pw; x++) {
                size_t at = ((size_t)(PASS_Y[p] + y * PASS_DY[p]) * pi->w + (size_t)(PASS_X[p] + x * PASS_DX[p])) * 4;
                memcpy(out + at, line + (size_t)x * 4, 4);
            }
        }
        raw += (stride + 1) * ph;
    }
    free(line);
    return 0;
}

uint8_t *m3g_png_decode(const uint8_t *data, size_t len, int *w, int *h)
{
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    PngInfo pi;
    uint8_t *idat, *raw = NULL, *out = NULL;
    size_t idat_len, rawlen;
    memset(&pi, 0, sizeof pi);
    if (len < 33 || memcmp(data, sig, 8) != 0 || read_chunks(data, len, &pi, &idat, &idat_len) != 0) {
        return NULL;
    }
    pi.channels = pi.ctype == 0 ? 1 : pi.ctype == 2 ? 3 : pi.ctype == 3 ? 1 : pi.ctype == 4 ? 2 : 4;
    if (pi.w == 0 || pi.h == 0 || pi.w > 16384 || pi.h > 16384 || (pi.depth != 1 && pi.depth != 2 && pi.depth != 4 &&
        pi.depth != 8 && pi.depth != 16) || (pi.ctype != 0 && pi.ctype != 2 && pi.ctype != 3 && pi.ctype != 4 && pi.ctype != 6)) {
        free(idat);
        return NULL;
    }
    rawlen = raw_length(&pi);
    raw = (uint8_t *)malloc(rawlen);
    out = (uint8_t *)malloc((size_t)pi.w * pi.h * 4);
    if (!raw || !out || m3g_zlib_decompress(idat, idat_len, raw, rawlen) != 0 || place_pixels(&pi, raw, out) != 0) {
        free(idat); free(raw); free(out);
        return NULL;
    }
    free(idat);
    free(raw);
    *w = (int)pi.w;
    *h = (int)pi.h;
    return out;
}

uint8_t *m3g_png_load_file(const char *path, int *w, int *h)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf, *img;
    long n;
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (uint8_t *)malloc(n > 0 ? (size_t)n : 1);
    if (!buf || n <= 0 || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    img = m3g_png_decode(buf, (size_t)n, w, h);
    free(buf);
    return img;
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, size_t n)
{
    static uint32_t table[256];
    size_t i;
    if (!table[1]) {
        uint32_t k, j;
        for (k = 0; k < 256; k++) {
            uint32_t c = k;
            for (j = 0; j < 8; j++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[k] = c;
        }
    }
    crc = ~crc;
    for (i = 0; i < n; i++) crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

static uint8_t *put32(uint8_t *o, uint32_t v)
{
    o[0] = (uint8_t)(v >> 24); o[1] = (uint8_t)(v >> 16); o[2] = (uint8_t)(v >> 8); o[3] = (uint8_t)v;
    return o + 4;
}

static uint8_t *put_chunk(uint8_t *o, const char *type, const uint8_t *body, size_t n)
{
    uint32_t crc = crc32_update(0, (const uint8_t *)type, 4);
    o = put32(o, (uint32_t)n);
    memcpy(o, type, 4);
    if (n) memcpy(o + 4, body, n);
    return put32(o + 4 + n, n ? crc32_update(crc, body, n) : crc);
}

uint8_t *m3g_png_encode(const uint8_t *rgba, int w, int h, size_t *len)
{
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    uint8_t ihdr[13] = {0};
    size_t stride = (size_t)w * 4, zlen = 0;
    uint8_t *raw = (uint8_t *)malloc((stride + 1) * (size_t)h), *z, *png, *o;
    int y;
    if (!raw) return NULL;
    for (y = 0; y < h; y++) {
        raw[(size_t)y * (stride + 1)] = 0;
        memcpy(raw + (size_t)y * (stride + 1) + 1, rgba + (size_t)y * stride, stride);
    }
    z = m3g_zlib_store(raw, (stride + 1) * (size_t)h, &zlen);
    free(raw);
    png = z ? (uint8_t *)malloc(8 + 25 + 12 + zlen + 12) : NULL;
    if (!png) { free(z); return NULL; }
    put32(ihdr, (uint32_t)w);
    put32(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8;
    ihdr[9] = 6;
    memcpy(png, sig, 8);
    o = put_chunk(png + 8, "IHDR", ihdr, 13);
    o = put_chunk(o, "IDAT", z, zlen);
    o = put_chunk(o, "IEND", NULL, 0);
    free(z);
    *len = (size_t)(o - png);
    return png;
}

int m3g_png_write(const char *path, const uint8_t *rgba, int w, int h)
{
    size_t len = 0;
    uint8_t *png = m3g_png_encode(rgba, w, h, &len);
    FILE *f = png ? fopen(path, "wb") : NULL;
    int ok = f && fwrite(png, 1, len, f) == len;
    free(png);
    if (!f) return -1;
    return fclose(f) == 0 && ok ? 0 : -1;
}
