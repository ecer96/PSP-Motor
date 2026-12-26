#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "modelo.h"
#include "plat.h"
#include "luz.h"
#include "lago.h"
#include "mar.h"
#include "sombra.h"
#include "texturas.h"
#include "visible.h"
#include "huella.h"

#define MAX_HUESOS 96
#define CONTORNO 0.014f

static Mat4 rec_vista, rec_proy;
static float rec_fin, tiempo;
static int rec_puesto, con_contorno = 1, luz_compartida;

void modelo_contorno(int si) { con_contorno = si; }

void modelo_tiempo(float t) { tiempo = t; }

void modelo_recorte(const Mat4 *vista, const Mat4 *proy, float niebla_fin)
{
    rec_puesto = vista != NULL;
    if (vista) {
        rec_vista = *vista;
        rec_proy = *proy;
        rec_fin = niebla_fin;
    }
}

static float paleta[MAX_HUESOS * 12];
static const Modelo *pal_de;                     /* de quién y en qué pose está la paleta: un modelo y los que usan su pose */
static Pose pal_pose;                            /* la piden varias veces por cuadro */

void modelo_paleta_soltar(void) { pal_de = NULL; }

static void sumar_pose(const Modelo *m, int a, float t, int bucle, float peso, int sumar)
{
    int n = m->nhuesos * 12;
    const float *m0, *m1;
    float k = 0.0f;
    if ((a < 0 || a >= m->nanims) && m->defecto >= 0) {
        a = m->defecto;                          /* sin animación puesta: su pose quieta */
        t = 0.0f;
    }
    if (a < 0 || a >= m->nanims) {
        m0 = m1 = m->reposo;
    } else {
        const AnimMod *an = &m->anim[a];
        float f = t * an->fps;
        if (bucle)
            f = fmodf(f, (float)an->cuadros);
        else if (f > an->cuadros - 1.001f)
            f = an->cuadros - 1.001f;
        if (f < 0)
            f = 0;
        int c0 = (int)f, c1 = (c0 + 1) % an->cuadros;
        k = f - c0;
        m0 = an->mats + c0 * n;
        m1 = an->mats + c1 * n;
    }
    for (int i = 0; i < n; i++) {
        float v = (m0[i] + (m1[i] - m0[i]) * k) * peso;
        paleta[i] = sumar ? paleta[i] + v : v;
    }
}

static void armar_paleta(const Modelo *m, const Pose *p)
{
    if (m->nhuesos > MAX_HUESOS)
        return;
    if (p && pal_de == m && memcmp(&pal_pose, p, sizeof(Pose)) == 0)
        return;
    pal_de = p ? m : NULL;
    if (!p) {
        memcpy(paleta, m->reposo, m->nhuesos * 48);
        return;
    }
    pal_pose = *p;
    sumar_pose(m, p->act, p->t_act, p->bucle_act, p->mezcla, 0);
    if (p->mezcla < 1.0f)
        sumar_pose(m, p->prev, p->t_prev, p->bucle_prev, 1.0f - p->mezcla, 1);
}

/* 3×4 por filas de la paleta → Mat4 por columnas */
static Mat4 de_paleta(int h)
{
    const float *a = paleta + h * 12;
    Mat4 r = m4_identidad();
    for (int f = 0; f < 3; f++)
        for (int c = 0; c < 4; c++)
            r.m[c * 4 + f] = a[f * 4 + c];
    return r;
}

/* Los 6 colores parejos de una malla (sombra, medio y luz; sin y con luz de punto). Se sacan al pedirlos. */
typedef struct { unsigned int c[3][2]; char hay[3][2]; float k[4]; } Tonos;

static unsigned int tono(Tonos *o, const LuzMalla *z, int flags, const float n[3])
{
    static const float EN[3] = {0, 0.3f, 1}, PUNTO[2] = {0.15f, 1};
    const float l = n[0] * z->sol[0] + n[1] * z->sol[1] + n[2] * z->sol[2];
    const float p = (n[0] * z->punto[0] + n[1] * z->punto[1] + n[2] * z->punto[2] - 0.15f) * 8;
    const int b = l <= 0.105f ? 0 : l >= 0.465f ? 2 : l >= 0.135f && l <= 0.435f ? 1 : -1, f = p <= 0 ? 0 : p >= 1 ? 1 : -1;
    float t[3];
    if (b >= 0 && f >= 0 && o->hay[b][f])
        return o->c[b][f];
    luz_tono(flags, b < 0 ? l : EN[b], f < 0 ? 0.15f + 0.85f * p : PUNTO[f], t);
    const unsigned int c = rgba(t[0] * o->k[0], t[1] * o->k[1], t[2] * o->k[2], o->k[3]);
    if (b >= 0 && f >= 0) {
        o->c[b][f] = c;
        o->hay[b][f] = 1;
    }
    return c;
}

/* Llena v (y c, el contorno) con la malla en pose y su color toon. */
static void armar(const MallaMod *s, const LuzMalla *z, Vert *v, Vert *c)
{
    int rigida = s->fijo >= 0;
    float br = (s->color & 0xff) / 255.0f, bg = ((s->color >> 8) & 0xff) / 255.0f,
          bb = ((s->color >> 16) & 0xff) / 255.0f, ba = ((s->color >> 24) & 0xff) / 255.0f;
    unsigned int oscuro = rgba(0.09f * 0.5f, 0.045f * 0.5f, 0.03f * 0.5f, 1.0f);
    const int parejo = !(s->flags & (MM_COLOR_VERT | MM_MULTIPLICAR | MM_AGUA | MM_SIN_LUZ));
    Tonos tonos = {.k = {br * z->brillo, bg * z->brillo, bb * z->brillo, ba}};
    for (int i = 0; i < s->nv; i++) {
        const VertMod *o = &s->v[i];
        float p[3], n[3];
        if (rigida) {
            memcpy(p, o->p, 12);
            memcpy(n, o->n, 12);
        } else if (o->w[0] > 0.999f) {           /* de un solo hueso, casi todos: sin mezclar ni emparejar la normal */
            const float *a = paleta + o->j[0] * 12;
            for (int r = 0; r < 3; r++, a += 4) {
                p[r] = a[0] * o->p[0] + a[1] * o->p[1] + a[2] * o->p[2] + a[3];
                n[r] = a[0] * o->n[0] + a[1] * o->n[1] + a[2] * o->n[2];
            }
        } else {
            p[0] = p[1] = p[2] = n[0] = n[1] = n[2] = 0.0f;
            for (int k = 0; k < 4; k++) {
                float w = o->w[k];
                if (w <= 0.0f)
                    continue;
                const float *a = paleta + o->j[k] * 12;
                for (int r = 0; r < 3; r++) {
                    p[r] += w * (a[r * 4] * o->p[0] + a[r * 4 + 1] * o->p[1] + a[r * 4 + 2] * o->p[2] + a[r * 4 + 3]);
                    n[r] += w * (a[r * 4] * o->n[0] + a[r * 4 + 1] * o->n[1] + a[r * 4 + 2] * o->n[2]);
                }
            }
            float ln = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (ln > 1e-6f) {
                n[0] /= ln; n[1] /= ln; n[2] /= ln;
            }
        }
        if (v && parejo) {
            v[i] = (Vert){o->uv[0], o->uv[1], tono(&tonos, z, s->flags, n), p[0], p[1], p[2]};
        } else if (v) {
            float t[3], brillo = z->brillo;
            luz_vertice(z, s->flags, n, t);
            float cr = br * brillo, cg = bg * brillo, cb = bb * brillo, ca = ba;
            if (s->flags & MM_COLOR_VERT) {
                cr *= o->w[0]; cg *= o->w[1]; cb *= o->w[2]; ca *= o->w[3];
            }
            v[i] = (Vert){o->uv[0], o->uv[1], rgba(t[0] * cr, t[1] * cg, t[2] * cb, ca),
                          p[0], p[1], p[2]};
        }
        if (c)
            c[i] = (Vert){0.5f, 0.5f, oscuro, p[0] + n[0] * CONTORNO, p[1] + n[1] * CONTORNO,
                          p[2] + n[2] * CONTORNO};
    }
}

static float copias;                             /* modelo_copias */
void modelo_copias(float alfa) { copias = alfa; }

static int tramo;
void modelo_tramo(int cual) { tramo = cual; }

/* Dibuja una malla (con piel o rígida) con toon y contorno. */
static void dibujar_malla(const Modelo *m, MallaMod *s, const Mat4 *mundo, float destello)
{
    Mat4 mm = *mundo;
    int rigida = s->fijo >= 0;
    const unsigned short *idx = s->idx + (tramo == 2 ? s->corte : 0);
    const int ni = tramo == 1 ? s->corte : tramo == 2 ? s->ni - s->corte : s->ni;
    if ((s->flags & MM_INVISIBLE) || !ni)
        return;
    if (rigida)
        mm = m4_mul(*mundo, de_paleta(s->fijo));
    if (rigida && rec_puesto) {
        Mat4 vm = m4_mul(rec_vista, mm);
        float fin = (s->flags & MM_MULTIPLICAR) && rec_fin > R_MULT_A ? R_MULT_A : rec_fin;
        if (!caja_visible(&vm, &rec_proy, s->min, s->max, 0.05f, fin))
            return;
    }
    if (mar_es(s)) {
        mar_juntar(s, &mm, tiempo);
        return;
    }
    if (s->flags & MM_AGUA)
        mar_pintar();                    /* lo que sigue va encima del mar */
    if (lago_es(s)) {
        lago_dibujar(s, &mm, tiempo);
        return;
    }
    LuzMalla z = luz_malla(&mm, destello);
    int bytes = s->nv * (int)sizeof(Vert), contorno = con_contorno && (s->flags & MM_CONTORNO);
    Vert *v, *c = NULL;
    if (rigida) {
        /* la pieza rígida se arma una vez; si la luz o el brillo cambian, solo sus colores */
        int primera = !s->hecho;
        if (primera) {
            s->hecho = plat_alinear(bytes);
            if (contorno) {
                s->borde = plat_alinear(bytes);
                armar(s, &z, NULL, s->borde);
                plat_cache(s->borde, bytes);
            }
        }
        const int cambio = copias != 0 ? luz_tono_cambio(&z, s->hecha) : luz_cambio(&z, s->hecha, 0) && !luz_compartida;
        const int dia = !primera && luz_dia_cambio(s->hecha);
        if (primera || dia || cambio) {
            if (!primera && !dia && s->nv <= 3000 && copias == 0) {
                /* otra copia (o una pieza que se mueve): en la memoria del cuadro, sin pisar la guardada
                   que la GPU puede estar leyendo */
                v = rend_temp(bytes);
                armar(s, &z, v, NULL);
                rend_listo(v, bytes);
            } else {
                armar(s, &z, s->hecho, NULL);
                luz_cambio(&z, s->hecha, 1);
                plat_cache(s->hecho, bytes);
                v = s->hecho;
            }
        } else {
            v = s->hecho;
        }
        c = s->borde;
    } else {
        v = rend_temp(bytes);
        c = contorno ? rend_temp(bytes) : NULL;
        armar(s, &z, v, c);
        rend_listo(v, bytes);
        if (c)
            rend_listo(c, bytes);
    }
    rend_modelo(&mm);
    rend_textura(s->tex >= 0 && s->tex < m->ntex ? m->tex[s->tex] : NULL);
    int modo = (s->flags & MM_TRANSPARENTE) ? (R_MEZCLA | R_RECORTE_ALFA) : 0;
    if (s->flags & MM_MULTIPLICAR)
        modo = R_MULTIPLICAR | R_SIN_ESCRIBIR_Z;
    if (s->flags & MM_AGUA)
        modo = R_MEZCLA | R_SIN_ESCRIBIR_Z | R_REPETIR;
    if (s->flags & MM_MOVER)
        rend_mover_textura(fmodf(tiempo * s->mover[0], 1.0f), fmodf(tiempo * s->mover[1], 1.0f));
    if (s->flags & MM_DOBLE)
        modo |= R_AMBAS_CARAS;
    if (copias > 0 && copias < 1) {
        rend_fantasma = copias;
        modo |= R_MEZCLA | R_FANTASMA;
    }
    if (copias >= 0)
        rend_triangulos(v, s->nv, idx, ni, modo);
    if (!(s->flags & (MM_MULTIPLICAR | MM_AGUA | MM_TRANSPARENTE)))
        sombra_anotar(v, s->nv, idx, ni, &mm);
    if (s->flags & MM_MOVER)
        rend_mover_textura(0, 0);
    if (c) {
        rend_textura(NULL);
        rend_triangulos(c, s->nv, idx, ni, R_CARAS_ATRAS);
    }
}

void modelo_dibujar(Modelo *m, const Pose *pose, const Mat4 *mundo, float destello)
{
    armar_paleta(m, pose);
    int cerrados = pose && pose->parpadeo < 0.0f;
    for (int i = 0; i < m->nmallas; i++) {
        MallaMod *s = &m->malla[i];
        if ((s->grupo == 1 && cerrados) || (s->grupo == 2 && !cerrados) || (s->grupo > 3 && pose && pose->tapa >> (s->grupo - 4) & 1))
            continue;
        dibujar_malla(m, s, mundo, destello);
    }
    if (m->agua)
        mar_pintar();
}

void modelo_dibujar_sobre(Modelo *r, const Modelo *cuerpo, const Pose *pose, const Mat4 *mundo, int grupos, const char *hueso,
                          const Mat4 *gira, float destello)
{
    armar_paleta(cuerpo, pose);
    if (gira) {
        Mat4 c = m4_mul(de_paleta(modelo_hueso(cuerpo, hueso)), *gira);
        for (int i = 0; i < 12; i++)
            paleta[(r->nhuesos - 1) * 12 + i] = c.m[i % 4 * 4 + i / 4];
    }
    for (int i = 0; i < r->nmallas; i++)
        if (grupos >> r->malla[i].grupo & 1)
            dibujar_malla(r, &r->malla[i], mundo, destello);
}

int modelo_dibujar_parte(Modelo *m, const char *malla, const Mat4 *mundo)
{
    int hay = 0;
    armar_paleta(m, NULL);
    luz_compartida = 1;
    for (int i = 0; i < m->nmallas; i++)
        if (strcmp(m->malla[i].nombre, malla) == 0) {
            dibujar_malla(m, &m->malla[i], mundo, 0);
            hay = 1;
        }
    luz_compartida = 0;
    return hay;
}

void modelo_punto(const Modelo *m, const Pose *pose, const Mat4 *mundo, int h, const float p[3],
                  float out[3])
{
    armar_paleta(m, pose);
    Mat4 mm = m4_mul(*mundo, de_paleta(h));
    m4_punto(&mm, p, out);
}
