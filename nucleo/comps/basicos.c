/* Componentes básicos: Suelo, Colision, Girar y Animador. */
#include <stddef.h>
#include <string.h>
#include "../juego.h"
#include "../toon.h"

/* ---- Suelo: plano de color (pasto) con toon; opcionalmente no deja salir ---- */
typedef struct { float ancho, largo, color[3]; int limite; } Suelo;

static const Campo C_SUELO[] = {
    {"ancho", CT_FLOAT, offsetof(Suelo, ancho), 1, 500},
    {"largo", CT_FLOAT, offsetof(Suelo, largo), 1, 500},
    {"color", CT_COLOR, offsetof(Suelo, color), 0, 1},
    {"limite", CT_BOOL, offsetof(Suelo, limite), 0, 1},
};

static void suelo_def(void *d)
{
    Suelo *s = d;
    s->ancho = s->largo = 30.0f;
    s->color[0] = 0.47f; s->color[1] = 0.74f; s->color[2] = 0.33f;
    s->limite = 1;
}

static void suelo_dibujar(Entidad *e, void *d, Juego *j)
{
    (void)j;
    if (e->mod)
        return;                                  /* con modelo ya se ve ese */
    Suelo *s = d;
    enum { N = 8 };                              /* en cuadritos: la PSP recorta mejor */
    Vert *v = rend_temp(N * N * 6 * (int)sizeof(Vert));
    float t[3];
    toon_banda(1.0f, TOON_MEDIO_PROP, t);
    unsigned int c = rgba(s->color[0] * t[0] * 0.5f, s->color[1] * t[1] * 0.5f, s->color[2] * t[2] * 0.5f, 1);
    int k = 0;
    for (int a = 0; a < N; a++)
        for (int b = 0; b < N; b++) {
            float x0 = -0.5f + (float)a / N, x1 = -0.5f + (float)(a + 1) / N;
            float z0 = -0.5f + (float)b / N, z1 = -0.5f + (float)(b + 1) / N;
            x0 *= s->ancho; x1 *= s->ancho; z0 *= s->largo; z1 *= s->largo;
            v[k++] = (Vert){0, 0, c, x0, 0, z0};
            v[k++] = (Vert){0, 0, c, x0, 0, z1};
            v[k++] = (Vert){0, 0, c, x1, 0, z1};
            v[k++] = (Vert){0, 0, c, x0, 0, z0};
            v[k++] = (Vert){0, 0, c, x1, 0, z1};
            v[k++] = (Vert){0, 0, c, x1, 0, z0};
        }
    rend_listo(v, k * (int)sizeof(Vert));
    float p[3] = {e->pos[0], e->pos[1], e->pos[2]}, r[3] = {0, e->rot[1], 0}, u[3] = {1, 1, 1};
    Mat4 m = m4_trs(p, r, u);
    rend_modelo(&m);
    rend_textura(NULL);
    rend_triangulos(v, k, NULL, k, 0);
}

const TipoComp COMP_SUELO = {"Suelo", "Plano de pasto; con limite no se puede salir de él",
                             sizeof(Suelo), C_SUELO, 4, suelo_def, NULL, NULL, suelo_dibujar};

/* ---- Piso: el modelo de esta entidad se puede pisar (escaleras, puentes) ---- */
typedef struct { int nada; } PisoComp;
static void piso_def(void *d) { ((PisoComp *)d)->nada = 0; }
const TipoComp COMP_PISO = {"Piso", "Se puede caminar encima del modelo (escaleras, puentes)", sizeof(PisoComp),
                            NULL, 0, piso_def, NULL, NULL, NULL};

/* ---- Colision: no se atraviesa; un círculo (radio × escala) o las paredes del modelo ---- */
typedef struct { float radio; int modelo; } Colision;
static const Campo C_COL[] = {
    {"radio", CT_FLOAT, offsetof(Colision, radio), 0.05f, 50},
    {"modelo", CT_BOOL, offsetof(Colision, modelo), 0, 1},
};
static void col_def(void *d) { ((Colision *)d)->radio = 1.0f; }
const TipoComp COMP_COLISION = {"Colision", "No deja pasar: un círculo, o la forma del modelo", sizeof(Colision), C_COL, 2,
                                col_def, NULL, NULL, NULL};

/* ---- Girar: da vueltas (adornos, objetos) ---- */
typedef struct { float grados_seg; } Girar;
static const Campo C_GIRAR[] = {{"grados_seg", CT_FLOAT, offsetof(Girar, grados_seg), -720, 720}};
static void girar_def(void *d) { ((Girar *)d)->grados_seg = 90.0f; }
static void girar_act(Entidad *e, void *d, Juego *j, float dt)
{
    (void)j;
    e->rot[1] = fmodf(e->rot[1] + ((Girar *)d)->grados_seg * dt, 360.0f);
}
const TipoComp COMP_GIRAR = {"Girar", "Da vueltas sobre Y", sizeof(Girar), C_GIRAR, 1, girar_def,
                             NULL, girar_act, NULL};

/* ---- Animador: reproduce una animación del modelo ---- */
typedef struct { char anim[MAX_TEXTO]; float velocidad; int bucle; } Animador;
static const Campo C_ANIM[] = {
    {"anim", CT_TEXTO, offsetof(Animador, anim), 0, 0},
    {"velocidad", CT_FLOAT, offsetof(Animador, velocidad), 0, 4},
    {"bucle", CT_BOOL, offsetof(Animador, bucle), 0, 1},
};
static void anim_def(void *d)
{
    Animador *a = d;
    a->velocidad = 1.0f;
    a->bucle = 1;
}
static void anim_act(Entidad *e, void *d, Juego *j, float dt)
{
    (void)j;
    Animador *a = d;
    if (!e->anim_puesta)
        entidad_animar(e, a->anim, a->bucle, 0, dt * a->velocidad);
}
const TipoComp COMP_ANIMADOR = {"Animador", "Reproduce una animación del modelo", sizeof(Animador),
                                C_ANIM, 3, anim_def, NULL, anim_act, NULL};
