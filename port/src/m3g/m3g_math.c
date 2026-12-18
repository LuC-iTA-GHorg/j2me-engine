/*
 * m3g_math.c - 4x4 matrix operations (see m3g_math.h).
 *
 * Source: JSR-184 v1.1 javadoc, Transform (postTranslate/postScale/postRotate) and Camera (setPerspective/setParallel).
 * Status: certain.
 */
#include "m3g_math.h"

#include <math.h>
#include <string.h>

#define M3G_PI 3.14159265358979323846

void m3g_mat_identity(M3GMatrix *a)
{
    memset(a->m, 0, sizeof a->m);
    a->m[0] = a->m[5] = a->m[10] = a->m[15] = 1.0f;
}

void m3g_mat_set(M3GMatrix *a, const float *rowmajor16)
{
    memcpy(a->m, rowmajor16, sizeof a->m);
}

void m3g_mat_mul(M3GMatrix *out, const M3GMatrix *a, const M3GMatrix *b)
{
    M3GMatrix r;
    int i, j, k;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            float s = 0.0f;
            for (k = 0; k < 4; k++) {
                s += a->m[4 * i + k] * b->m[4 * k + j];
            }
            r.m[4 * i + j] = s;
        }
    }
    *out = r;
}

void m3g_mat_post_translate(M3GMatrix *a, float tx, float ty, float tz)
{
    M3GMatrix t;
    m3g_mat_identity(&t);
    t.m[3] = tx;
    t.m[7] = ty;
    t.m[11] = tz;
    m3g_mat_mul(a, a, &t);
}

void m3g_mat_post_scale(M3GMatrix *a, float sx, float sy, float sz)
{
    M3GMatrix s;
    m3g_mat_identity(&s);
    s.m[0] = sx;
    s.m[5] = sy;
    s.m[10] = sz;
    m3g_mat_mul(a, a, &s);
}

void m3g_mat_post_rotate(M3GMatrix *a, float angle_deg, float ax, float ay, float az)
{
    M3GMatrix r;
    float len = sqrtf(ax * ax + ay * ay + az * az);
    float c, s, k;
    if (len == 0.0f) {
        return; /* the API throws for a zero axis with a non-zero angle; a zero angle is the identity */
    }
    ax /= len;
    ay /= len;
    az /= len;
    c = cosf((float)(angle_deg * M3G_PI / 180.0));
    s = sinf((float)(angle_deg * M3G_PI / 180.0));
    k = 1.0f - c;
    m3g_mat_identity(&r);
    r.m[0] = ax * ax * k + c;       r.m[1] = ax * ay * k - az * s;  r.m[2] = ax * az * k + ay * s;
    r.m[4] = ay * ax * k + az * s;  r.m[5] = ay * ay * k + c;       r.m[6] = ay * az * k - ax * s;
    r.m[8] = az * ax * k - ay * s;  r.m[9] = az * ay * k + ax * s;  r.m[10] = az * az * k + c;
    m3g_mat_mul(a, a, &r);
}

void m3g_mat_transpose(M3GMatrix *a)
{
    int i, j;
    for (i = 0; i < 4; i++) {
        for (j = i + 1; j < 4; j++) {
            float t = a->m[4 * i + j];
            a->m[4 * i + j] = a->m[4 * j + i];
            a->m[4 * j + i] = t;
        }
    }
}

void m3g_mat_apply(const M3GMatrix *a, const float in[4], float out[4])
{
    float r[4];
    int i;
    for (i = 0; i < 4; i++) {
        r[i] = a->m[4 * i] * in[0] + a->m[4 * i + 1] * in[1] + a->m[4 * i + 2] * in[2] + a->m[4 * i + 3] * in[3];
    }
    memcpy(out, r, sizeof r);
}

/* Gauss-Jordan elimination with partial pivoting on an augmented [A | I] matrix, in double precision. */
int m3g_mat_invert(M3GMatrix *a)
{
    double w[4][8];
    int i, j, k;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            w[i][j] = a->m[4 * i + j];
            w[i][4 + j] = (i == j) ? 1.0 : 0.0;
        }
    }
    for (i = 0; i < 4; i++) {
        int p = i;
        for (k = i + 1; k < 4; k++) {
            if (fabs(w[k][i]) > fabs(w[p][i])) {
                p = k;
            }
        }
        if (fabs(w[p][i]) < 1e-30) {
            return 0;
        }
        for (j = 0; j < 8; j++) {
            double t = w[i][j];
            w[i][j] = w[p][j];
            w[p][j] = t;
        }
        {
            double pivot = w[i][i];
            for (j = 0; j < 8; j++) {
                w[i][j] /= pivot;
            }
        }
        for (k = 0; k < 4; k++) {
            double f = w[k][i];
            if (k != i && f != 0.0) {
                for (j = 0; j < 8; j++) {
                    w[k][j] -= f * w[i][j];
                }
            }
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            a->m[4 * i + j] = (float)w[i][4 + j];
        }
    }
    return 1;
}

void m3g_mat_perspective(M3GMatrix *a, float fovy_deg, float aspect, float near_d, float far_d)
{
    float h = tanf((float)(fovy_deg * M3G_PI / 360.0));
    float w = aspect * h;
    float d = far_d - near_d;
    memset(a->m, 0, sizeof a->m);
    a->m[0] = 1.0f / w;
    a->m[5] = 1.0f / h;
    a->m[10] = -(near_d + far_d) / d;
    a->m[11] = -2.0f * near_d * far_d / d;
    a->m[14] = -1.0f;
}

void m3g_mat_parallel(M3GMatrix *a, float height, float aspect, float near_d, float far_d)
{
    float h = height;
    float w = aspect * h;
    float d = far_d - near_d;
    memset(a->m, 0, sizeof a->m);
    a->m[0] = 2.0f / w;
    a->m[5] = 2.0f / h;
    a->m[10] = -2.0f / d;
    a->m[11] = -(near_d + far_d) / d;
    a->m[15] = 1.0f;
}
