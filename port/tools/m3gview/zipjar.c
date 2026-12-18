/*
 * zipjar.c - minimal ZIP reader: end-of-central-directory record, central directory, local header, inflate.
 *
 * Source: PKWARE APPNOTE (ZIP file format). Status: certain (reads the target game's JAR).
 */
#include "zipjar.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "inflate.h"

static uint32_t u16(const uint8_t *p)
{
    return p[0] | ((uint32_t)p[1] << 8);
}

static uint32_t u32(const uint8_t *p)
{
    return u16(p) | (u16(p + 2) << 16);
}

static uint8_t *read_file(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    long len;
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (uint8_t *)malloc(len > 0 ? (size_t)len : 1);
    if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) {
        free(buf);
        buf = NULL;
    }
    fclose(f);
    *n = (size_t)len;
    return buf;
}

static uint8_t *extract(const uint8_t *z, size_t zn, const uint8_t *cd, size_t *size, char *err, size_t errsz)
{
    uint32_t method = u16(cd + 10), csize = u32(cd + 20), usize = u32(cd + 24), lho = u32(cd + 42);
    const uint8_t *lh;
    uint8_t *out;
    if ((size_t)lho + 30 > zn || u32(z + lho) != 0x04034b50u) {
        snprintf(err, errsz, "bad local header");
        return NULL;
    }
    lh = z + lho;
    lh += 30 + u16(lh + 26) + u16(lh + 28);
    if ((size_t)(lh - z) + csize > zn) {
        snprintf(err, errsz, "entry exceeds the file");
        return NULL;
    }
    out = (uint8_t *)malloc(usize ? usize : 1);
    if (!out) {
        return NULL;
    }
    if ((method == 0 && csize == usize && (memcpy(out, lh, usize), 1)) ||
        (method == 8 && inflate_raw(lh, csize, out, usize) == (long)usize)) {
        *size = usize;
        return out;
    }
    free(out);
    snprintf(err, errsz, "cannot decompress entry (method %u)", method);
    return NULL;
}

uint8_t *zipjar_read(const char *jar_path, const char *name, size_t *size, char *err, size_t errsz)
{
    size_t zn, i;
    uint8_t *z = read_file(jar_path, &zn), *res = NULL;
    const uint8_t *cd;
    uint32_t entries, k;
    if (!z) {
        snprintf(err, errsz, "cannot read %s", jar_path);
        return NULL;
    }
    for (i = zn >= 22 ? zn - 22 : 0; i > 0 && u32(z + i) != 0x06054b50u; i--) {
    }
    if (zn < 22 || u32(z + i) != 0x06054b50u) {
        snprintf(err, errsz, "not a ZIP file");
        free(z);
        return NULL;
    }
    entries = u16(z + i + 10);
    cd = z + u32(z + i + 16);
    snprintf(err, errsz, "entry %s not found", name);
    for (k = 0; k < entries && (size_t)(cd - z) + 46 <= zn && u32(cd) == 0x02014b50u; k++) {
        uint32_t nl = u16(cd + 28);
        if (nl == strlen(name) && memcmp(cd + 46, name, nl) == 0) {
            res = extract(z, zn, cd, size, err, errsz);
            break;
        }
        cd += 46 + nl + u16(cd + 30) + u16(cd + 32);
    }
    free(z);
    return res;
}
