#include <math.h>
#include <string.h>
#include "luz.h"
#include "modelo.h"
#include "toon.h"

static float ambiente[3] = {1, 1, 1};
static float punto[3], punto_dir[3];             /* color de la luz de punto y hacia dónde queda, en el mundo */

void modelo_luz(const float c[3]) { memcpy(ambiente, c, sizeof(ambiente)); }

void modelo_luz_punto(const float c[3], const float d[3])
{
    float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 1e-6f;
    for (int i = 0; i < 3; i++) {
        punto[i] = c[i];
        punto_dir[i] = d[i] / l;
    }
}

LuzMalla luz_malla(const Mat4 *m, float destello)
{
    LuzMalla l;
    float ls = 0;
    for (int i = 0; i < 3; i++) {
        l.sol[i] = m->m[i * 4] * TOON_SOL[0] + m->m[i * 4 + 1] * TOON_SOL[1] + m->m[i * 4 + 2] * TOON_SOL[2];
        l.punto[i] = m->m[i * 4] * punto_dir[0] + m->m[i * 4 + 1] * punto_dir[1] + m->m[i * 4 + 2] * punto_dir[2];
        ls += l.sol[i] * l.sol[i];
    }
    ls = sqrtf(ls) + 1e-9f;
    for (int i = 0; i < 3; i++) {
        l.sol[i] /= ls;
        l.punto[i] /= ls;
    }
    l.brillo = 0.5f * (1.0f + destello * 0.9f);
    return l;
}

int luz_cambio(const LuzMalla *l, float guarda[8], int apuntar)
{
    const float a[8] = {l->sol[0], l->sol[1], l->sol[2], ambiente[0], ambiente[1], ambiente[2], l->brillo, punto[0] + punto[1] + punto[2]};
    float d = a[7];                              /* cerca de una luz de punto se rehace siempre: titila */
    for (int i = 0; i < 8; i++)
        d += fabsf(a[i] - guarda[i]);
    if (apuntar)
        memcpy(guarda, a, sizeof(a));
    return d > 1e-3f;
}

int luz_dia_cambio(const float g[8])
{
    return fabsf(ambiente[0] - g[3]) + fabsf(ambiente[1] - g[4]) + fabsf(ambiente[2] - g[5]) > 1e-3f;
}

int luz_tono_cambio(const LuzMalla *l, const float g[8])
{
    return fabsf(ambiente[0] - g[3]) + fabsf(ambiente[1] - g[4]) + fabsf(ambiente[2] - g[5]) + fabsf(l->brillo - g[6]) > 1e-3f;
}

/* l: cuánto mira al sol; p: cuánto a la luz de punto (de 0.15 a 1). */
void luz_tono(int flags, float l, float p, float t[3])
{
    if (flags & MM_LUZ_BLENDER)
        toon_banda_blender(l, t);
    else
        toon_banda(l, TOON_MEDIO_PERSONAJE, t);
    for (int k = 0; k < 3; k++)
        t[k] = t[k] * ambiente[k] + punto[k] * p;
}

void luz_vertice(const LuzMalla *z, int flags, const float n[3], float t[3])
{
    if (flags & (MM_MULTIPLICAR | MM_AGUA | MM_SIN_LUZ)) {
        t[0] = t[1] = t[2] = 1.0f;               /* capa encima: la luz ya la trae lo de abajo */
        return;
    }
    float p = (n[0] * z->punto[0] + n[1] * z->punto[1] + n[2] * z->punto[2] - 0.15f) * 8;
    p = p < 0 ? 0.15f : p > 1 ? 1 : 0.15f + 0.85f * p;       /* toon: solo el lado que ve la luz */
    luz_tono(flags, n[0] * z->sol[0] + n[1] * z->sol[1] + n[2] * z->sol[2], p, t);
}
