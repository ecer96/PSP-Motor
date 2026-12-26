/* Agua quieta de los lagos. Los puntos se arman una vez y luego solo se mecen las texturas. */
#include <math.h>
#include "agua.h"
#include "lago.h"
#include "plat.h"

#define ANCHO_FONDO 9.0f                             /* metros que mide el dibujo de cada capa */
#define ANCHO_VETAS 8.0f

/* Por su color: el azul del mar pasa de 0.93 y el de un lago nunca;
   la cascada y la espuma son blancas o grises. */
int lago_es(const MallaMod *s)
{
    return (s->flags & MM_AGUA) && (s->flags & MM_COLOR_VERT) && s->fijo >= 0 && s->nv > 0 &&
           s->v[0].w[2] < 0.93f && s->v[0].w[0] < s->v[0].w[2] - 0.2f;
}

static float suave(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

static void armar(MallaMod *s, const LuzMalla *z)
{
    const int bytes = s->nv * (int)sizeof(Vert);
    float luz[3];
    if (!s->hecho)
        s->hecho = plat_alinear(bytes);
    if (!s->borde)                                   /* el agua no lleva contorno: ahí va la segunda capa */
        s->borde = plat_alinear(bytes);
    if (!s->hecho || !s->borde)
        return;
    luz_vertice(z, MM_LUZ_BLENDER, (const float[3]){0, 1, 0}, luz);
    luz_cambio(z, s->hecha, 1);
    for (int e = 0; e < 3; e++)
        luz[e] *= z->brillo;
    for (int i = 0; i < s->nv; i++) {
        const VertMod *o = &s->v[i];
        const float f = (o->w[3] - 0.35f) / 0.60f;   /* su opacidad dice lo hondo: 1 - e^(-metros / 1.8) */
        const float h = f <= 0 ? 0 : f > 0.99f ? 8 : -1.8f * logf(1 - f);
        const float orilla = suave(h / 0.4f), hondo = suave(h / 1.4f), fosa = suave((h - 1.4f) / 4);
        const float claro[3] = {1.30f - 0.38f * hondo - 0.24f * fosa, 1.22f - 0.26f * hondo - 0.24f * fosa, 1.14f - 0.14f * hondo - 0.20f * fosa};
        s->hecho[i] = (Vert){o->p[0] / ANCHO_FONDO, o->p[2] / ANCHO_FONDO,
            rgba(claro[0] * luz[0], claro[1] * luz[1], claro[2] * luz[2], 0.30f + 0.28f * orilla + 0.36f * hondo), o->p[0], o->p[1], o->p[2]};
        s->borde[i] = (Vert){o->p[0] / ANCHO_VETAS, o->p[2] / ANCHO_VETAS,
            rgba(luz[0], luz[1], luz[2], 0.35f + 0.25f * orilla + 0.20f * hondo - 0.15f * fosa), o->p[0], o->p[1], o->p[2]};
    }
    plat_cache(s->hecho, bytes);
    plat_cache(s->borde, bytes);
}

void lago_dibujar(MallaMod *s, const Mat4 *mundo, float t)
{
    const LuzMalla z = luz_malla(mundo, 0);
    if (!agua_modo)
        return;
    if (!s->borde || luz_cambio(&z, s->hecha, 0))
        armar(s, &z);
    if (!s->hecho || !s->borde)
        return;
    rend_modelo(mundo);
    for (int k = 0; k < 2; k++) {                    /* cada capa se mece por su lado: el agua respira, pero no corre */
        RTex *x = agua_capa(k);
        if (!x)
            return;
        rend_textura(x);
        if (k)
            rend_mover_textura(0.06f * sinf(t * 0.31f) + 0.5f, 0.05f * cosf(t * 0.23f) + fmodf(t * 0.012f, 1));
        else
            rend_mover_textura(-0.05f * sinf(t * 0.21f), -0.05f * cosf(t * 0.17f));
        rend_triangulos(k ? s->borde : s->hecho, s->nv, s->idx, s->ni, R_MEZCLA | R_SIN_ESCRIBIR_Z | R_REPETIR);
    }
    rend_mover_textura(0, 0);
}
