/*
 * m3g_math.h - 4x4 matrices with the semantics of javax.microedition.m3g.Transform.
 *
 * Source: JSR-184 v1.1 javadoc (Transform, Camera). Status: certain.
 * Matrices are row-major (element 4*row+col, the order of Transform.get/set) and act on column vectors.
 */
#ifndef M3G_MATH_H
#define M3G_MATH_H

typedef struct M3GMatrix {
    float m[16];
} M3GMatrix;

void m3g_mat_identity(M3GMatrix *a);
void m3g_mat_set(M3GMatrix *a, const float *rowmajor16);
/* out = a * b (out may alias a or b) */
void m3g_mat_mul(M3GMatrix *out, const M3GMatrix *a, const M3GMatrix *b);
/* a = a * T, a * S, a * R (the "post" operations of Transform); angle in degrees */
void m3g_mat_post_translate(M3GMatrix *a, float tx, float ty, float tz);
void m3g_mat_post_scale(M3GMatrix *a, float sx, float sy, float sz);
void m3g_mat_post_rotate(M3GMatrix *a, float angle_deg, float ax, float ay, float az);
/* Returns 0 (and leaves a untouched) when the matrix is singular. */
int m3g_mat_invert(M3GMatrix *a);
void m3g_mat_transpose(M3GMatrix *a);
/* out = a * in (in and out are 4-component column vectors; they may alias) */
void m3g_mat_apply(const M3GMatrix *a, const float in[4], float out[4]);
/* Projection matrices of Camera.setPerspective / setParallel. */
void m3g_mat_perspective(M3GMatrix *a, float fovy_deg, float aspect, float near_d, float far_d);
void m3g_mat_parallel(M3GMatrix *a, float height, float aspect, float near_d, float far_d);

#endif
