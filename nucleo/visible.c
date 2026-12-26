#include "visible.h"

int caja_visible(const Mat4 *vm, const Mat4 *proy, const float min[3], const float max[3],
                 float holgura, float niebla_fin)
{
    int afuera = 0x7f;                           /* un bit por plano: queda si las 8 esquinas están fuera */
    for (int i = 0; i < 8 && afuera; i++) {
        float p[3] = {(i & 1) ? max[0] + holgura : min[0] - holgura,
                      (i & 2) ? max[1] + holgura : min[1] - holgura,
                      (i & 4) ? max[2] + holgura : min[2] - holgura};
        float v[3];
        m4_punto(vm, p, v);
        float w = -v[2];                         /* distancia hacia el frente de la cámara */
        float x = proy->m[0] * v[0], y = proy->m[5] * v[1], z = proy->m[10] * v[2] + proy->m[14];
        int f = 0;
        if (x < -w) f |= 1;
        if (x > w) f |= 2;
        if (y < -w) f |= 4;
        if (y > w) f |= 8;
        if (z < -w) f |= 16;
        if (z > w) f |= 32;
        if (w > niebla_fin) f |= 64;
        afuera &= f;
    }
    return afuera == 0;
}
