/* Sol: de dónde viene la luz (bandas toon y sombras) y qué tan fuertes son las sombras.
   Cielo: la bóveda con degradado, nubes que avanzan, el disco del sol y estrellas. Solo se dibuja si la cámara lo alcanza a ver. */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "../ambiente.h"
#include "../ganchos.h"
#include "../sombra.h"
#include "../toon.h"

typedef struct { float giro, altura, color[3], sombra; } Sol;
static const Campo C_SOL[] = {
    {"giro", CT_FLOAT, offsetof(Sol, giro), -180, 180, NULL},
    {"altura", CT_FLOAT, offsetof(Sol, altura), 5, 90, NULL},
    {"color", CT_COLOR, offsetof(Sol, color), 0, 0, NULL},
    {"sombra", CT_FLOAT, offsetof(Sol, sombra), 0, 1, NULL},
};
typedef struct { char modelo_fx[MAX_TEXTO]; float arriba[3], nubes, viento; int sol, estrellas; } Cielo;
static const Campo C_CIELO[] = {
    {"modelo_fx", CT_TEXTO, offsetof(Cielo, modelo_fx), 0, 0, NULL},
    {"arriba", CT_COLOR, offsetof(Cielo, arriba), 0, 0, NULL},
    {"nubes", CT_FLOAT, offsetof(Cielo, nubes), 0, 1, NULL},
    {"viento", CT_FLOAT, offsetof(Cielo, viento), 0, 10, NULL},
    {"sol", CT_BOOL, offsetof(Cielo, sol), 0, 1, NULL},
    {"estrellas", CT_INT, offsetof(Cielo, estrellas), 0, 80, NULL},
};

static const Sol *el_sol;

static void *unico(Juego *j, const char *comp)
{
    for (int i = 0; i < j->escena->n; i++) {
        void *d = entidad_comp(&j->escena->ent[i], comp);
        if (d)
            return d;
    }
    return NULL;
}

void sol_poner(Juego *j)
{
    const float *k = dia_luz(), *e = j->escena->luz, l[3] = {e[0] * k[0], e[1] * k[1], e[2] * k[2]};
    el_sol = unico(j, "Sol");
    float g = (el_sol ? el_sol->giro : -48.37f) * GRAD, a = (el_sol ? el_sol->altura : 53.04f) * GRAD;
    TOON_SOL[0] = sinf(g) * cosf(a);
    TOON_SOL[1] = sinf(a);
    TOON_SOL[2] = cosf(g) * cosf(a);
    modelo_luz(el_sol ? (const float[3]){l[0] * el_sol->color[0], l[1] * el_sol->color[1], l[2] * el_sol->color[2]} : l);
}

/* El piso donde cae la sombra de lo que está en p: altura y ladera. Recorre el terreno: lo que no se mueve, que lo guarde. */
int sombra_piso(Juego *j, const float p[3], PisoSombra *s)
{
    Piso a, b, c;
    if (!juego_suelo(j, p[0], p[2], &a) || fabsf(p[1] - a.y) > 3)
        return 0;
    float n[3] = {0, 1, 0}, y = a.y;
    if (p[1] - a.y > 0.25f) {                    /* arriba de una escalera o plataforma: el piso es donde está parado */
        y = p[1];
    } else if (juego_suelo(j, p[0] + 0.5f, p[2], &b) && juego_suelo(j, p[0], p[2] + 0.5f, &c) && fabsf(b.y - a.y) < 0.4f && fabsf(c.y - a.y) < 0.4f) {
        n[0] = -(b.y - a.y) * 2;
        n[2] = -(c.y - a.y) * 2;
    }
    s->y = y;
    memcpy(s->n, n, sizeof(n));
    return 1;
}

/* Lo que se dibuje después proyecta sombra: del sol, y más de una luz si tiene una cerca. */
void sombra_en(const float p[3], const PisoSombra *s)
{
    float d[3], l = 0;
    if (!el_sol || el_sol->sombra <= 0) {
        sombra_empezar(NULL, NULL, NULL);
        return;
    }
    ambiente_hacia(p, d);
    for (int i = 0; i < 3; i++) {
        d[i] = TOON_SOL[i] + d[i] * 2.5f;
        l += d[i] * d[i];
    }
    l = 1 / sqrtf(l + 1e-6f);
    for (int i = 0; i < 3; i++)
        d[i] *= l;
    d[1] = fmaxf(d[1], 0.5f);                    /* que no se alargue de más */
    sombra_empezar((const float[3]){p[0], s->y + 0.035f, p[2]}, s->n, d);
}

/* Al filo de una orilla el piso se dobla y la sombra quedaba enterrada: acomoda el plano, a lo largo y de lado,
   para que lo que cubre la sombra salga por encima. En lo plano solo mira dos puntos. */
static void sombra_orilla(Juego *j, const float p[3], PisoSombra *s)
{
    enum { LADO = 22 };                          /* cm: medio ancho de la sombra */
    const float h = hypotf(TOON_SOL[0], TOON_SOL[2]), w = LADO * 0.01f;
    if (h < 0.05f || p[1] - s->y > 0.25f)
        return;
    const float dx = -TOON_SOL[0] / h, dz = -TOON_SOL[2] / h, largo = fminf(1.5f * h / fmaxf(TOON_SOL[1], 0.5f), 1.6f);
    float alto[2][2], sube = -0.8f, lado = 0;
    int igual = 1;
    for (int k = 1; k >= 0; k--) {               /* la punta y a la mitad, a cada orilla de la sombra */
        const float l = largo * (k ? 1 : 0.5f);
        for (int q = 0; q < 2; q++) {
            const float c = q ? w : -w, x = dx * l - dz * c, z = dz * l + dx * c;
            Piso a;
            if (!juego_suelo(j, p[0] + x, p[2] + z, &a))
                return;
            alto[k][q] = a.y - s->y;
            igual &= fabsf(alto[k][q] + s->n[0] * x + s->n[2] * z) < 0.06f;
        }
        if (k && igual)
            return;
        lado += (alto[k][1] - alto[k][0]) / (4 * w);
    }
    lado = fmaxf(-1.2f, fminf(1.2f, lado));
    for (int k = 0; k < 2; k++)
        for (int q = 0; q < 2; q++)
            sube = fmaxf(sube, (alto[k][q] - lado * (q ? w : -w)) / (largo * (k ? 1 : 0.5f)));
    sube = fminf(sube, 2);
    s->n[0] = -sube * dx + lado * dz;
    s->n[2] = -sube * dz - lado * dx;
}

/* Lo mismo para lo que se mueve. NULL = ya no. */
void sombra_personaje(Juego *j, const float p[3])
{
    PisoSombra s;
    if (p && el_sol && el_sol->sombra > 0 && sombra_piso(j, p, &s)) {
        sombra_orilla(j, p, &s);
        sombra_en(p, &s);
    } else {
        sombra_empezar(NULL, NULL, NULL);
    }
}

float sol_sombra(void) { return el_sol ? el_sol->sombra * (1 - 0.6f * dia_nublado()) : 0; }

void cielo_dibujar(Juego *j)
{
    enum { ANI = 6, LAD = 16, NC = (ANI - 1) * LAD * 6 };
    static const float alto[ANI] = {-20, 0, 10, 26, 52, 90}, sube[ANI] = {0, 0, 0.3f, 0.62f, 0.9f, 1};
    const Cielo *z = unico(j, "Cielo");
    Camara3 c = ambiente_camara(j);
    if (!z || asinf(c.f[1]) - j->cam_fov * 0.5f * GRAD > 0.05f)
        return;                                  /* la cámara mira hacia abajo: no se ve el cielo */
    const float *o = j->cam_ojo;
    float h[3], arriba[3];
    dia_cielo(j->escena->cielo, h);
    dia_cielo(z->arriba, arriba);
    static const unsigned char q[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    Mat4 id = m4_identidad();
    Vert *v = rend_temp(NC * (int)sizeof(Vert)), *u = rend_temp(NC * (int)sizeof(Vert));
    int n = 0;
    for (int a = 0; a < ANI - 1; a++)
        for (int s = 0; s < LAD; s++)
            for (int t = 0; t < 6; t++) {
                int k = a + q[t][0];
                float e = alto[k] * GRAD, g = 2 * PI_F * (s + q[t][1]) / LAD, m = sube[k], r = cosf(e) * 120;
                v[n] = (Vert){0.5f, 0.5f, rgba((h[0] + (arriba[0] - h[0]) * m) * 0.5f, (h[1] + (arriba[1] - h[1]) * m) * 0.5f,
                                               (h[2] + (arriba[2] - h[2]) * m) * 0.5f, 1),
                              o[0] + sinf(g) * r, o[1] + sinf(e) * 120, o[2] + cosf(g) * r};
                /* las nubes van en un techo plano: por eso se juntan hacia el horizonte */
                float te = tanf(fmaxf(alto[k], 6) * GRAD), lejos = k == ANI - 1 ? 0 : 40 / te;
                u[n] = v[n];
                u[n].u = (o[0] + sinf(g) * lejos) / 130;
                u[n].v = (o[2] + cosf(g) * lejos) / 130;
                u[n++].color = rgba(0.5f, 0.5f, 0.5f, k < 2 ? 0 : z->nubes * (k == 2 ? 0.45f : 0.9f));
            }
    rend_modelo(&id);
    rend_textura(NULL);
    rend_listo(v, NC * (int)sizeof(Vert));
    rend_triangulos(v, NC, NULL, NC, R_AMBAS_CARAS | R_SIN_ESCRIBIR_Z | R_SIN_NIEBLA);
    const RTex *t = ambiente_textura(z->modelo_fx, "brillo");
    if (t && (z->sol || z->estrellas) && dia_nublado() < 0.5f) {
        Vert *b = rend_temp(82 * 6 * (int)sizeof(Vert));
        int m = 0;
        for (int i = 0; i < z->estrellas && i < 80; i++) {
            float g = ambiente_azar(i, 5) * 6.28f, e = (8 + 70 * ambiente_azar(i, 6)) * GRAD, l = 0.45f + 0.4f * sinf(j->t * 1.5f + i * 2.4f);
            float p[3] = {o[0] + sinf(g) * cosf(e) * 110, o[1] + sinf(e) * 110, o[2] + cosf(g) * cosf(e) * 110};
            float w = 0.7f + 1.1f * ambiente_azar(i, 7);
            m += ambiente_cuadro_cam(b + m, p, c.x, c.y, w, w, 0.504f, 0.008f, 0.996f, 0.992f, rgba(0.45f, 0.48f, 0.5f, l));
        }
        if (z->sol) {
            const float *k = el_sol ? el_sol->color : (const float[3]){1, 1, 1};
            float p[3] = {o[0] + TOON_SOL[0] * 110, o[1] + TOON_SOL[1] * 110, o[2] + TOON_SOL[2] * 110};
            unsigned int col = rgba(0.5f * k[0], 0.46f * k[1], 0.34f * k[2], 1);
            m += ambiente_cuadro_cam(b + m, p, c.x, c.y, 34, 34, 0.004f, 0.008f, 0.496f, 0.992f, col);
            m += ambiente_cuadro_cam(b + m, p, c.x, c.y, 26, 26, 0.504f, 0.008f, 0.996f, 0.992f, col);
        }
        rend_listo(b, m * (int)sizeof(Vert));
        rend_textura(t);
        rend_triangulos(b, m, NULL, m, R_SUMAR | R_AMBAS_CARAS | R_SIN_ESCRIBIR_Z | R_SIN_NIEBLA);
    }
    t = ambiente_textura(z->modelo_fx, "jirones");
    if (t && z->nubes > 0) {
        rend_listo(u, NC * (int)sizeof(Vert));
        rend_textura(t);
        rend_mover_textura(fmodf(j->t * z->viento / 130, 1), 0);
        rend_triangulos(u, NC, NULL, NC, R_MEZCLA | R_AMBAS_CARAS | R_SIN_ESCRIBIR_Z | R_SIN_NIEBLA | R_REPETIR);
        rend_mover_textura(0, 0);
    }
}

static void sol_def(void *d) { *(Sol *)d = (Sol){-48.37f, 53.04f, {1, 1, 1}, 0.38f}; }
static void cielo_def(void *d) { *(Cielo *)d = (Cielo){"ambiente_fx", {0.24f, 0.50f, 0.86f}, 0.85f, 1.5f, 1, 0}; }
const TipoComp COMP_SOL = {"Sol", "De dónde viene la luz, su color y qué tan fuertes son las sombras", sizeof(Sol), C_SOL, 4, sol_def, NULL, NULL, NULL};
const TipoComp COMP_CIELO = {"Cielo", "Bóveda del cielo: degradado hacia el color de la escena, nubes, sol y estrellas", sizeof(Cielo), C_CIELO, 6,
                             cielo_def, NULL, NULL, NULL};
