/* El mar sin shaders: la CPU mueve los puntos con cuatro olas, el color va de la
   orilla a lo hondo en cada punto, la espuma es una textura acostada sobre la profundidad (por eso
   sigue la costa, y al correrla sube y baja) y encima se deslizan destellos. */
#include <math.h>
#include <stdlib.h>
#include "agua.h"
#include "luz.h"
#include "mar.h"
#include "plat.h"

#define JUNTAS 96
#define CERCA 34.0f                                  /* más lejos las olas ya no se notan: se queda quieto */
#define ENTERAS 20.0f                                /* hasta aquí van completas; de aquí a CERCA se van apagando */
#define FONDO 9.0f                                   /* metros que mide cada dibujo */
#define DESTELLOS 7.0f
#define ESPUMA 6.0f
#define HONDO_ESPUMA 3.0f                            /* metros de profundidad que abarca el dibujo de la espuma */

typedef struct { unsigned char fase[4], fuerza, r, g, b; } Punto;
struct Mar { Punto *p; float *hondo; Vert *espuma; int hay_espuma; };

/* ángulo (grados), altura y largo (m) */
static const float OLA[4][3] = {{0, 0.06f, 20}, {53, 0.05f, 12}, {114, 0.04f, 7}, {342, 0.03f, 4}};
static float seno[256];
static RTex *tex[3];
static Juego *juego;
static MallaMod *junta[JUNTAS];
static Mat4 lugar;
static float tiempo;
static int njuntas;

int mar_es(const MallaMod *s)                        /* por su color, como en lago.c */
{
    return (s->flags & MM_AGUA) && (s->flags & MM_COLOR_VERT) && s->fijo >= 0 && s->nv > 0 && s->v[0].w[2] >= 0.93f &&
           s->v[0].w[0] < s->v[0].w[2] - 0.2f;
}

void mar_liberar(struct Mar *m)
{
    if (!m)
        return;
    free(m->p);
    free(m->hondo);
    free(m->espuma);
    free(m);
}

static float suave(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

/* Rayitas de sol acostadas y, de vez en cuando, una estrella de cuatro picos. */
static float destello(float u, float v)
{
    float f = 0;
    for (int i = 0; i < 34; i++) {
        float x = u - agua_azar(i, 1, 131), y = v - agua_azar(i, 2, 131);
        const float mide = 0.5f + 0.5f * agua_azar(i, 3, 131);
        x = (x - floorf(x + 0.5f)) / mide;
        y = (y - floorf(y + 0.5f)) / mide;
        if (fminf(fabsf(x), fabsf(y)) > 0.05f || fabsf(x) > 0.4f || fabsf(y) > 0.4f)
            continue;                                /* aquí ya no llega su luz */
        if (i < 5)
            f += expf(-powf(x * x / 0.0016f, 0.5f) - powf(y * y / 0.00004f, 0.5f)) + expf(-powf(y * y / 0.0012f, 0.5f) - powf(x * x / 0.00004f, 0.5f));
        else
            f += 0.75f * mide * expf(-x * x / 0.0011f - (y - x * x * 1.5f) * (y - x * x * 1.5f) / 0.00005f);
    }
    return f;
}

static int pintar_texturas(void)
{
    enum { L = 128 };
    unsigned char *px = malloc(1024 + L * L);
    if (!px)
        return 0;
    for (int i = 0; i < 256; i++)
        seno[i] = sinf(i * 2 * PI_F / 256);
    for (int k = 0; k < 3; k++) {                    /* 0 fondo gris (el color lo pone cada punto), 1 espuma, 2 destellos */
        for (int i = 0; i < 256; i++) {
            px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = k ? 255 : i;
            px[i * 4 + 3] = k ? i : 255;
        }
        for (int y = 0; y < L; y++)
            for (int x = 0; x < L; x++) {
                const float u = (x + 0.5f) / L, v = (y + 0.5f) / L;
                float f;
                if (k == 0) {                        /* manchas anchas, como el agua cuando le pega el viento */
                    f = 0.90f + (agua_ruido(u, v, 3, 4, 101) - 0.5f) * 0.20f + (agua_ruido(u, v, 6, 11, 103) - 0.5f) * 0.16f;
                } else if (k == 1) {                 /* v es lo hondo: en 0 está la orilla */
                    const float h = (v > 0.57f ? v - 1 : v) * HONDO_ESPUMA, n = agua_ruido(u, 0.5f, 5, 1, 111) - 0.5f, m = agua_ruido(u, 0.5f, 13, 1, 113) - 0.5f;
                    const float borde = 0.17f + n * 0.20f + m * 0.10f, raya = 0.52f + n * 0.26f - m * 0.10f;
                    const float encaje = suave((agua_ruido(u, v, 16, 12, 117) - 0.42f) * 6);
                    f = 1 - suave((h - borde) / 0.05f);
                    f = fmaxf(f, (1 - suave((h - borde) / 0.26f)) * encaje * 0.65f);
                    f = fmaxf(f, (1 - suave(fabsf(h - raya) / 0.055f)) * 0.60f * suave((agua_ruido(u, 0.25f, 7, 1, 119) - 0.36f) * 6));
                } else {
                    f = destello(u, v);
                }
                px[1024 + y * L + x] = (unsigned char)(fmaxf(0, fminf(1, f)) * 255);
            }
        tex[k] = rend_textura_crear(L, L, 5, px);
    }
    free(px);
    return 1;
}

/* Lo que no cambia con la luz: qué tan hondo está cada punto (negativo = ya es tierra) y en qué va cada ola. */
static struct Mar *nuevo(const MallaMod *s)
{
    struct Mar *m = calloc(1, sizeof(*m));
    if (!m || !(m->p = malloc(s->nv * sizeof(Punto))) || !(m->hondo = malloc(s->nv * sizeof(float)))) {
        mar_liberar(m);
        return NULL;
    }
    for (int i = 0; i < s->nv; i++) {
        const float *q = s->v[i].p, f = (s->v[i].w[3] - 0.35f) / 0.60f;
        float w[3];
        Piso y;
        m4_punto(&lugar, q, w);
        m->hondo[i] = juego && juego_suelo(juego, w[0], w[2], &y) ? w[1] - y.y : f > 0.98f ? 8 : f <= 0 ? 0 : -2.0f * logf(1 - f);
        for (int k = 0; k < 4; k++) {
            const float g = OLA[k][0] * GRAD, d = (w[0] * cosf(g) - w[2] * sinf(g)) / OLA[k][2];
            m->p[i].fase[k] = (unsigned char)(int)((d - floorf(d)) * 256);
        }
        m->p[i].fuerza = (unsigned char)(255 * suave(m->hondo[i] / 1.4f));
        if (m->hondo[i] > -0.5f && m->hondo[i] < 1.7f)
            m->hay_espuma = 1;
    }
    for (int i = 0; i + 2 < s->ni && !m->hay_espuma; i += 3)         /* un risco: pasa de tierra a hondo en un solo tramo */
        for (int e = 1; e < 3; e++)
            m->hay_espuma |= (m->hondo[s->idx[i]] < 0) != (m->hondo[s->idx[i + e]] < 0);
    return m;
}

/* Todo lo que tarda se hace en el primer cuadro de la escena, no cuando el mar entra a la vista. */
void mar_escena(Juego *j)
{
    juego = j;
    for (int i = 0; i < j->escena->n; i++) {
        const Entidad *e = &j->escena->ent[i];
        for (int k = 0; e->mod && e->mod->agua && k < e->mod->nmallas; k++) {
            MallaMod *s = &e->mod->malla[k];
            if (s->mar || !mar_es(s) || (!tex[0] && !pintar_texturas()))
                continue;
            lugar = entidad_matriz(e);
            s->mar = nuevo(s);
            agua_capa(1);                            /* la deja lista desde ahora: si no, da un tirón la primera vez que se use */
        }
    }
}

static void armar(MallaMod *s, const LuzMalla *z)
{
    struct Mar *m = s->mar;
    const int bytes = s->nv * (int)sizeof(Vert);
    float luz[3];
    if (!s->hecho)
        s->hecho = plat_alinear(bytes);
    if (!s->borde)                                   /* no lleva contorno: ahí van los destellos */
        s->borde = plat_alinear(bytes);
    if (m->hay_espuma && !m->espuma)
        m->espuma = plat_alinear(bytes);
    if (!s->hecho || !s->borde || (m->hay_espuma && !m->espuma))
        return;
    luz_vertice(z, MM_LUZ_BLENDER, (const float[3]){0, 1, 0}, luz);
    luz_cambio(z, s->hecha, 1);
    for (int i = 0; i < s->nv; i++) {
        const VertMod *o = &s->v[i];
        const float x = o->p[0], y = o->p[1], w = o->p[2], h = fmaxf(-0.9f, fminf(1.4f, m->hondo[i]));
        unsigned char c[3];
        for (int e = 0; e < 3; e++)
            c[e] = (unsigned char)(fminf(1, o->w[e] * luz[e] * z->brillo) * 255);
        m->p[i].r = c[0];
        m->p[i].g = c[1];
        m->p[i].b = c[2];
        s->hecho[i] = (Vert){x / FONDO, w / FONDO, (unsigned)(o->w[3] * 255) << 24 | c[2] << 16 | c[1] << 8 | c[0], x, y, w};
        s->borde[i] = (Vert){x / DESTELLOS, w / DESTELLOS,
            rgba(luz[0] * z->brillo, luz[1] * z->brillo, luz[2] * z->brillo, 0.85f * suave((m->hondo[i] - 0.4f) / 1.5f)), x, y, w};
        if (m->espuma)
            m->espuma[i] = (Vert){(x * 0.8f + w * 0.6f) / ESPUMA, h / HONDO_ESPUMA,
                rgba(luz[0] * z->brillo, luz[1] * z->brillo, luz[2] * z->brillo, 0.92f * (1 - suave((h - 0.6f) / 0.8f))), x, y, w};
    }
    plat_cache(s->hecho, bytes);
    plat_cache(s->borde, bytes);
    if (m->espuma)
        plat_cache(m->espuma, bytes);
}

void mar_juntar(MallaMod *s, const Mat4 *mundo, float t)
{
    if (!agua_modo || (!tex[0] && !pintar_texturas()))
        return;
    if (njuntas == JUNTAS)
        mar_pintar();
    lugar = *mundo;
    tiempo = t;
    if (!s->mar && !(s->mar = nuevo(s)))
        return;
    const LuzMalla z = luz_malla(mundo, 0);
    if (!s->borde || luz_cambio(&z, s->hecha, 0))
        armar(s, &z);
    if (s->hecho && s->borde)
        junta[njuntas++] = s;
}

float mar_ola(float x, float z)
{
    float alto = 0;
    for (int k = 0; k < 4; k++) {
        const float g = OLA[k][0] * GRAD, d = (x * cosf(g) - z * sinf(g)) / OLA[k][2];
        alto += OLA[k][1] * sinf(2 * PI_F * (d - fmodf(tiempo * sqrtf(9.8f / (2 * PI_F * OLA[k][2])), 1)));
    }
    return alto;
}

/* Las olas de este instante; el agua se aclara en las crestas y se oscurece en los valles. */
static const Vert *olas(const MallaMod *s, const int avance[4])
{
    float cx = (s->min[0] + s->max[0]) / 2, cz = (s->min[2] + s->max[2]) / 2;     /* la cámara, vista desde el mar */
    if (juego) {
        const float d[3] = {juego->cam_ojo[0] - lugar.m[12], 0, juego->cam_ojo[2] - lugar.m[14]};
        cx = lugar.m[0] * d[0] + lugar.m[2] * d[2];
        cz = lugar.m[8] * d[0] + lugar.m[10] * d[2];
    }
    const float ax = fmaxf(0, fmaxf(s->min[0] - cx, cx - s->max[0])), az = fmaxf(0, fmaxf(s->min[2] - cz, cz - s->max[2]));
    if (ax * ax + az * az > CERCA * CERCA)
        return s->hecho;
    const int bytes = s->nv * (int)sizeof(Vert);
    Vert *v = rend_temp(bytes);
    if (!v)
        return s->hecho;
    for (int i = 0; i < s->nv; i++) {
        const Punto *p = &s->mar->p[i];
        float alto = 0;
        for (int k = 0; k < 4; k++)
            alto += OLA[k][1] * seno[(p->fase[k] - avance[k]) & 255];
        /* se apagan antes del cuadro quieto de junto: si no, entre los dos se abre una rendija */
        const float dx = s->hecho[i].x - cx, dz = s->hecho[i].z - cz;
        const float queda = (CERCA * CERCA - dx * dx - dz * dz) * (1 / (CERCA * CERCA - ENTERAS * ENTERAS));
        alto *= p->fuerza * (1 / 255.0f) * (queda < 0 ? 0 : queda > 1 ? 1 : queda);
        const int luz = 256 + (int)(alto * 420);
        const int r = p->r * luz >> 8, g = p->g * luz >> 8, b = p->b * luz >> 8;
        v[i] = s->hecho[i];
        v[i].y += alto;
        v[i].color = (v[i].color & 0xff000000u) | (b > 255 ? 255 : b) << 16 | (g > 255 ? 255 : g) << 8 | (r > 255 ? 255 : r);
    }
    rend_listo(v, bytes);
    return v;
}

void mar_pintar(void)
{
    enum { MODO = R_MEZCLA | R_SIN_ESCRIBIR_Z | R_REPETIR };
    const float t = tiempo;
    int avance[4];
    if (!njuntas)
        return;
    for (int k = 0; k < 4; k++)                      /* cada ola corre según su largo, como en el agua de verdad */
        avance[k] = (int)(fmodf(t * sqrtf(9.8f / (2 * PI_F * OLA[k][2])), 1) * 256);
    rend_modelo(&lugar);
    for (int c = 0; c < 3; c++) {
        rend_textura(tex[c]);
        if (c == 0)
            rend_mover_textura(fmodf(t * 0.010f, 1), fmodf(t * 0.016f, 1));
        else if (c == 1)                             /* la espuma sube a la arena y regresa */
            rend_mover_textura(0.03f * sinf(t * 0.4f), 0.048f * sinf(t * 0.95f) + 0.014f * sinf(t * 1.7f));
        else
            rend_mover_textura(fmodf(t * 0.035f, 1), 0.06f * sinf(t * 0.5f));
        for (int i = 0; i < njuntas; i++) {
            MallaMod *s = junta[i];
            const Vert *v = c == 0 ? olas(s, avance) : c == 1 ? s->mar->espuma : s->borde;
            if (v)
                rend_triangulos(v, s->nv, s->idx, s->ni, MODO);
        }
    }
    rend_mover_textura(0, 0);
    njuntas = 0;
}
