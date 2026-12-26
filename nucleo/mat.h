/* Matemáticas del motor. Matrices 4×4 por columnas (como OpenGL y la GU de la PSP). */
#ifndef MAT_H
#define MAT_H

#include <math.h>
#include <string.h>

#define PI_F 3.14159265f
#define GRAD 0.0174532925f

typedef struct { float m[16]; } Mat4;

static inline Mat4 m4_identidad(void)
{
    Mat4 r;
    memset(&r, 0, sizeof(r));
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

static inline Mat4 m4_mul(Mat4 a, Mat4 b)
{
    Mat4 r;
    for (int c = 0; c < 4; c++)
        for (int f = 0; f < 4; f++)
            r.m[c * 4 + f] = a.m[0 * 4 + f] * b.m[c * 4 + 0] + a.m[1 * 4 + f] * b.m[c * 4 + 1] +
                             a.m[2 * 4 + f] * b.m[c * 4 + 2] + a.m[3 * 4 + f] * b.m[c * 4 + 3];
    return r;
}

/* Traslación · rotación (Y, luego X, luego Z, en grados) · escala. */
static inline Mat4 m4_trs(const float p[3], const float rot[3], const float esc[3])
{
    float cy = cosf(rot[1] * GRAD), sy = sinf(rot[1] * GRAD);
    float cx = cosf(rot[0] * GRAD), sx = sinf(rot[0] * GRAD);
    float cz = cosf(rot[2] * GRAD), sz = sinf(rot[2] * GRAD);
    /* R = Ry · Rx · Rz */
    float r00 = cy * cz + sy * sx * sz, r01 = -cy * sz + sy * sx * cz, r02 = sy * cx;
    float r10 = cx * sz, r11 = cx * cz, r12 = -sx;
    float r20 = -sy * cz + cy * sx * sz, r21 = sy * sz + cy * sx * cz, r22 = cy * cx;
    Mat4 m;
    m.m[0] = r00 * esc[0]; m.m[1] = r10 * esc[0]; m.m[2] = r20 * esc[0]; m.m[3] = 0;
    m.m[4] = r01 * esc[1]; m.m[5] = r11 * esc[1]; m.m[6] = r21 * esc[1]; m.m[7] = 0;
    m.m[8] = r02 * esc[2]; m.m[9] = r12 * esc[2]; m.m[10] = r22 * esc[2]; m.m[11] = 0;
    m.m[12] = p[0]; m.m[13] = p[1]; m.m[14] = p[2]; m.m[15] = 1;
    return m;
}

static inline Mat4 m4_perspectiva(float fov_grad, float aspecto, float cerca, float lejos)
{
    float f = 1.0f / tanf(fov_grad * GRAD * 0.5f);
    Mat4 m;
    memset(&m, 0, sizeof(m));
    m.m[0] = f / aspecto;
    m.m[5] = f;
    m.m[10] = (lejos + cerca) / (cerca - lejos);
    m.m[11] = -1.0f;
    m.m[14] = 2.0f * lejos * cerca / (cerca - lejos);
    return m;
}

static inline Mat4 m4_mirar(const float ojo[3], const float meta[3])
{
    float f[3] = {meta[0] - ojo[0], meta[1] - ojo[1], meta[2] - ojo[2]};
    float lf = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]) + 1e-9f;
    f[0] /= lf; f[1] /= lf; f[2] /= lf;
    float s[3] = {f[1] * 0 - f[2] * 1, f[2] * 0 - f[0] * 0, f[0] * 1 - f[1] * 0};   /* f × arriba */
    float ls = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]) + 1e-9f;
    s[0] /= ls; s[1] /= ls; s[2] /= ls;
    float u[3] = {s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0]};
    Mat4 m = m4_identidad();
    m.m[0] = s[0]; m.m[4] = s[1]; m.m[8] = s[2];
    m.m[1] = u[0]; m.m[5] = u[1]; m.m[9] = u[2];
    m.m[2] = -f[0]; m.m[6] = -f[1]; m.m[10] = -f[2];
    m.m[12] = -(s[0] * ojo[0] + s[1] * ojo[1] + s[2] * ojo[2]);
    m.m[13] = -(u[0] * ojo[0] + u[1] * ojo[1] + u[2] * ojo[2]);
    m.m[14] = f[0] * ojo[0] + f[1] * ojo[1] + f[2] * ojo[2];
    return m;
}

/* Punto por matriz (con traslación). */
static inline void m4_punto(const Mat4 *a, const float p[3], float out[3])
{
    for (int f = 0; f < 3; f++)
        out[f] = a->m[f] * p[0] + a->m[4 + f] * p[1] + a->m[8 + f] * p[2] + a->m[12 + f];
}

/* Dirección por matriz (sin traslación). */
static inline void m4_dir(const Mat4 *a, const float d[3], float out[3])
{
    for (int f = 0; f < 3; f++)
        out[f] = a->m[f] * d[0] + a->m[4 + f] * d[1] + a->m[8 + f] * d[2];
}

static inline float angulo_hacia(float actual, float meta, float paso)
{
    float d = fmodf(meta - actual + 3 * PI_F, 2 * PI_F) - PI_F;
    if (d > paso) d = paso;
    if (d < -paso) d = -paso;
    return actual + d;
}

#endif
