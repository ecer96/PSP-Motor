/* Dibujo del agua de los ríos, como la de los juegos de PSP: dos capas translúcidas que se cruzan.
   Abajo el turquesa con manchas hondas y claras; encima, vetas finas de luz que se juntan en puntos
   brillantes. Los dibujos se calculan una vez y se repiten sin que se note el corte. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "agua.h"
#include "luz.h"
#include "modelo.h"
#include "plat.h"
#include "visible.h"

#define LADO 128
#define ANCHO_FONDO 7.0f                             /* metros que mide el dibujo de cada capa */
#define LARGO_FONDO 11.0f
#define ANCHO_VETAS 6.0f
#define LARGO_VETAS 10.0f

int agua_modo = 1;
static RTex *capa[2];

static float suave(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

float agua_azar(int x, int y, int s)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u;
    h = (h ^ h >> 13) * 1274126177u;
    return (h ^ h >> 16) / 4294967295.0f;
}

/* Cuánto empuja la esquina (i, j) hacia un punto a (x, y) de ella: cada una mira para un lado al azar. */
static float esquina(int i, int j, int s, float x, float y)
{
    const float g = agua_azar(i, j, s) * 2 * PI_F;
    return cosf(g) * x + sinf(g) * y;
}

/* Ruido suave (de 0 a 1, casi siempre cerca de 0.5) que se repite cada px × py casillas; u y v van de 0 a 1. */
float agua_ruido(float u, float v, int px, int py, int s)
{
    const float x = u * px, y = v * py, fx = floorf(x), fy = floorf(y), rx = x - fx, ry = y - fy;
    const float a = rx * rx * rx * (rx * (rx * 6 - 15) + 10), b = ry * ry * ry * (ry * (ry * 6 - 15) + 10);
    const int i = (((int)fx % px) + px) % px, j = (((int)fy % py) + py) % py, i1 = (i + 1) % px, j1 = (j + 1) % py;
    const float p = esquina(i, j, s, rx, ry) * (1 - a) + esquina(i1, j, s, rx - 1, ry) * a,
                q = esquina(i, j1, s, rx, ry - 1) * (1 - a) + esquina(i1, j1, s, rx - 1, ry - 1) * a;
    return 0.5f + 0.72f * (p * (1 - b) + q * b);
}

/* Línea delgada donde el ruido cruza la mitad: torcida, como las vetas de luz bajo el agua. */
static float veta(float u, float v, int px, int py, int s, float fina)
{
    const float a = u + (agua_ruido(u, v, 4, 3, s + 1) - 0.5f) * 0.26f, b = v + (agua_ruido(u, v, 3, 4, s + 2) - 0.5f) * 0.24f;
    const float d = fabsf(agua_ruido(a, b, px, py, s) - 0.5f) * fina;
    return 1 / (1 + d * d);
}

static void paleta(unsigned char *p, const float (*c)[4], int n)
{
    for (int i = 0; i < 256; i++) {
        float t = i / 255.0f * (n - 1);
        int k = (int)t < n - 2 ? (int)t : n - 2;
        for (int e = 0; e < 4; e++)
            p[i * 4 + e] = (unsigned char)(c[k][e] + (c[k + 1][e] - c[k][e]) * (t - k) + 0.5f);
    }
}

static int pintar_capas(void)
{
    static const float FONDO[][4] = {{0, 78, 118, 255}, {4, 116, 156, 255}, {14, 152, 186, 255}, {52, 194, 212, 255}},
                       VETAS[][4] = {{120, 226, 236, 0}, {120, 226, 236, 70}, {140, 236, 242, 140}, {200, 250, 250, 205}};
    unsigned char *px = malloc(1024 + LADO * LADO);
    if (!px)
        return 0;
    for (int k = 0; k < 2; k++) {
        paleta(px, k ? VETAS : FONDO, 4);
        for (int y = 0; y < LADO; y++)
            for (int x = 0; x < LADO; x++) {
                const float u = (x + 0.5f) / LADO, v = (y + 0.5f) / LADO;
                float f;
                if (k) {                             /* donde dos vetas se cruzan, brilla más */
                    const float a = veta(u, v, 6, 3, 11, 17), b = veta(u, v, 5, 4, 37, 22), c = veta(u, v, 9, 4, 53, 12), hay = suave(agua_ruido(u, v, 3, 2, 71) * 2.4f - 0.7f);
                    f = (a * 0.50f + b * 0.36f + c * 0.20f + a * b * 0.7f) * (0.30f + 0.70f * hay) - 0.05f;
                } else {
                    f = 0.42f + (agua_ruido(u, v, 3, 2, 5) - 0.5f) * 1.5f + (agua_ruido(u, v, 7, 4, 9) - 0.5f) * 0.8f + veta(u, v, 5, 3, 23, 8) * 0.24f - 0.08f;
                }
                px[1024 + y * LADO + x] = (unsigned char)(fmaxf(0, fminf(1, f)) * 255);
            }
        capa[k] = rend_textura_crear(LADO, LADO, 5, px);
    }
    free(px);
    return 1;
}

RTex *agua_capa(int k)
{
    return capa[0] || pintar_capas() ? capa[k] : NULL;
}

/* Lo de cada punto: poco hondo es más claro y deja ver la arena; en la orilla se desvanece. */
static void armar(TrozoAgua *t, const LuzMalla *z)
{
    const Rio *r = &agua_rios[t->rio];
    const int nv = t->n * AGUA_PUNTOS, bytes = nv * (int)sizeof(Vert);
    float luz[3], largo = 0;
    luz_vertice(z, MM_LUZ_BLENDER, (const float[3]){0, 1, 0}, luz);
    luz_cambio(z, t->hecha, 1);
    for (int k = 0; k < 2; k++)
        if (!t->v[k] && !(t->v[k] = plat_alinear(bytes)))
            return;
    for (int a = 1; a <= t->de; a++)                 /* la textura sigue pareja de un trozo a otro */
        largo += hypotf(r->c[a].x - r->c[a - 1].x, r->c[a].z - r->c[a - 1].z) * 0.01f;
    const float vuelta[2] = {floorf(largo / LARGO_FONDO), floorf(largo / LARGO_VETAS)};
    for (int a = 0; a < t->n; a++) {
        const CorteAgua *c = &r->c[t->de + a];
        const float medio = hypotf(c->dx, c->dz) * 0.01f;
        if (a)
            largo += hypotf(c->x - c[-1].x, c->z - c[-1].z) * 0.01f;
        for (int p = 0; p < AGUA_PUNTOS; p++) {
            const float h = c->hondo[p] * 0.01f, orilla = suave(h / 0.22f), hondo = suave(h / 1.1f), w = agua_lado[p] * medio;
            const float claro[3] = {1.30f - 0.38f * hondo, 1.22f - 0.26f * hondo, 1.14f - 0.14f * hondo};
            float q[3];
            agua_punto(c, p, q);
            t->v[0][a * AGUA_PUNTOS + p] = (Vert){w / ANCHO_FONDO, largo / LARGO_FONDO - vuelta[0],
                rgba(claro[0] * luz[0] * z->brillo, claro[1] * luz[1] * z->brillo, claro[2] * luz[2] * z->brillo, orilla * (0.58f + 0.34f * hondo)), q[0], q[1], q[2]};
            t->v[1][a * AGUA_PUNTOS + p] = (Vert){w / ANCHO_VETAS, largo / LARGO_VETAS - vuelta[1],
                rgba(luz[0] * z->brillo, luz[1] * z->brillo, luz[2] * z->brillo, orilla * (0.55f + 0.35f * hondo)), q[0], q[1], q[2]};
        }
    }
    plat_cache(t->v[0], bytes);
    plat_cache(t->v[1], bytes);
}

void agua_dibujar(Juego *j, const Mat4 *vista, const Mat4 *proy, float niebla_fin)
{
    static unsigned short __attribute__((aligned(64))) idx[8 * (AGUA_PUNTOS - 1) * 6];      /* los mismos para todos los trozos */
    const Mat4 id = m4_identidad();
    agua_trozar();
    if (!agua_modo || !agua_ntrozos || (!capa[0] && !pintar_capas()))
        return;
    if (!idx[1]) {
        int n = 0;
        for (int a = 0; a < 8; a++)
            for (int p = 0; p + 1 < AGUA_PUNTOS; p++) {
                const int o = a * AGUA_PUNTOS + p;
                const int q[6] = {o, o + 1, o + AGUA_PUNTOS, o + 1, o + AGUA_PUNTOS + 1, o + AGUA_PUNTOS};
                for (int e = 0; e < 6; e++)
                    idx[n++] = (unsigned short)q[e];
            }
        plat_cache(idx, sizeof(idx));
    }
    const float t = j->jugando ? j->t : (float)fmod(plat_segundos(), 3600);       /* en el editor también corre */
    const LuzMalla z = luz_malla(&id, 0);
    rend_modelo(&id);
    for (int k = 0; k < 2; k++) {                    /* todo el fondo y luego todas las vetas: cambia menos de textura */
        rend_textura(capa[k]);
        for (int i = 0; i < agua_ntrozos; i++) {
            TrozoAgua *w = &agua_trozos[i];
            if (!caja_visible(vista, proy, w->min, w->max, 0.1f, niebla_fin))
                continue;
            if (!k && (!w->v[1] || luz_cambio(&z, w->hecha, 0)))
                armar(w, &z);
            if (!w->v[1])
                continue;
            const float va = agua_rios[w->rio].corriente * t;
            if (k)                                   /* las vetas van más rápido y se mecen al revés que el fondo */
                rend_mover_textura(0.10f * sinf(t * 0.37f) + 0.5f, -fmodf(va * 1.25f / LARGO_VETAS, 1));
            else
                rend_mover_textura(-0.06f * sinf(t * 0.29f), -fmodf(va * 0.7f / LARGO_FONDO, 1));
            rend_triangulos(w->v[k], w->n * AGUA_PUNTOS, idx, (w->n - 1) * (AGUA_PUNTOS - 1) * 6, R_MEZCLA | R_SIN_ESCRIBIR_Z | R_REPETIR | R_AMBAS_CARAS);
        }
    }
    rend_mover_textura(0, 0);
}
