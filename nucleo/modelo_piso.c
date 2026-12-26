/* Pisar modelos: a qué altura está la superficie de un modelo en un punto (suelos, escaleras, agua). */
#include <math.h>
#include "modelo.h"

/* ¿el hueso de la pieza está en su lugar de fábrica (identidad)? */
static int hueso_quieto(const float *a)
{
    static const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    for (int i = 0; i < 12; i++)
        if (fabsf(a[i] - id[i]) > 1e-4f)
            return 0;
    return 1;
}

int modelo_altura(const Modelo *m, float x, float z, float tope, float *alto, float *inclinada)
{
    int hay = 0;
    for (int k = 0; k < m->nmallas; k++) {
        const MallaMod *s = &m->malla[k];
        if (s->fijo < 0 || (s->flags & MM_MULTIPLICAR) || !hueso_quieto(m->reposo + s->fijo * 12) ||
            x < s->min[0] || x > s->max[0] || z < s->min[2] || z > s->max[2])
            continue;
        for (int i = 0; i + 2 < s->ni; i += 3) {
            const float *a = s->v[s->idx[i]].p, *b = s->v[s->idx[i + 1]].p, *c = s->v[s->idx[i + 2]].p;
            float d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
            if (fabsf(d) < 1e-9f)
                continue;                        /* cara vertical: no se pisa */
            float u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / d;
            float v = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / d;
            if (u < -1e-4f || v < -1e-4f || u + v > 1.0001f)
                continue;
            float y = u * a[1] + v * b[1] + (1 - u - v) * c[1];
            if (y > tope || (hay && y <= *alto))
                continue;
            float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            float nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2],
                  nz = e1[0] * e2[1] - e1[1] * e2[0];
            hay = 1;
            *alto = y;
            *inclinada = fabsf(ny) / (sqrtf(nx * nx + ny * ny + nz * nz) + 1e-9f);
        }
    }
    return hay;
}
