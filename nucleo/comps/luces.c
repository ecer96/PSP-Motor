/* Luz: alumbra el piso y los modelos alrededor. */
#include <math.h>
#include <stddef.h>
#include "../ambiente.h"
#include "../ganchos.h"

#define LEJOS 30.0f
#define NG 6                                     /* nodos por lado del charco de luz */

typedef struct {
    char modelo_fx[MAX_TEXTO];
    float color[3], alcance, altura, fuerza;
    int titila, piso;
    float donde[4], y[NG * NG];                  /* el piso medido, y dónde se midió */
} Luz;
static const Campo C_LUZ[] = {
    {"modelo_fx", CT_TEXTO, offsetof(Luz, modelo_fx), 0, 0, NULL},
    {"color", CT_COLOR, offsetof(Luz, color), 0, 0, NULL},
    {"alcance", CT_FLOAT, offsetof(Luz, alcance), 0.5f, 20, NULL},
    {"altura", CT_FLOAT, offsetof(Luz, altura), 0, 10, NULL},
    {"fuerza", CT_FLOAT, offsetof(Luz, fuerza), 0, 2, NULL},
    {"titila", CT_BOOL, offsetof(Luz, titila), 0, 1, NULL},
    {"piso", CT_BOOL, offsetof(Luz, piso), 0, 1, NULL},
};
LuzViva luces[MAX_LUCES];
int nluces;

float ambiente_azar(float a, float b)
{
    float s = sinf(a * 12.9898f + b * 78.233f) * 437.585f;
    return s - floorf(s);
}

Camara3 ambiente_camara(const Juego *j)
{
    Camara3 c;
    float l = 0;
    for (int i = 0; i < 3; i++) {
        c.f[i] = j->cam_ojo[i] - j->cam_meta[i];
        l += c.f[i] * c.f[i];
    }
    l = sqrtf(l) + 1e-6f;
    for (int i = 0; i < 3; i++)
        c.f[i] /= l;
    l = hypotf(c.f[0], c.f[2]) + 1e-6f;
    c.x[0] = c.f[2] / l; c.x[1] = 0; c.x[2] = -c.f[0] / l;
    c.y[0] = c.f[1] * c.x[2]; c.y[1] = c.f[2] * c.x[0] - c.f[0] * c.x[2]; c.y[2] = -c.f[1] * c.x[0];
    return c;
}

int ambiente_cuadro_cam(Vert *v, const float c[3], const float x[3], const float y[3], float w, float h,
                        float u0, float v0, float u1, float v1, unsigned int color)
{
    static const signed char q[6][2] = {{-1, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, -1}, {1, 1}};
    for (int i = 0; i < 6; i++) {
        float a = q[i][0] * w, b = q[i][1] * h;
        v[i] = (Vert){q[i][0] < 0 ? u0 : u1, q[i][1] > 0 ? v0 : v1, color,
                      c[0] + x[0] * a + y[0] * b, c[1] + x[1] * a + y[1] * b, c[2] + x[2] * a + y[2] * b};
    }
    return 6;
}

const RTex *ambiente_textura(const char *modelo, const char *malla)
{
    Modelo *m = modelo[0] ? recursos_modelo(modelo) : NULL;
    for (int i = 0; m && i < m->nmallas; i++)
        if (strcmp(m->malla[i].nombre, malla) == 0 && m->malla[i].tex >= 0)
            return m->tex[m->malla[i].tex];
    return NULL;
}

static float titileo(float t, float fase)
{
    return 0.85f + 0.1f * sinf(t * 9 + fase) + 0.07f * sinf(t * 23 + fase * 2);
}

static float lejos_de(const Juego *j, const float p[3]) { return hypotf(p[0] - j->cam_meta[0], p[2] - j->cam_meta[2]); }

void ambiente_juntar(Juego *j)
{
    nluces = 0;
    for (int i = 0; i < j->escena->n && nluces < MAX_LUCES; i++) {
        Entidad *e = &j->escena->ent[i];
        Luz *z = entidad_comp(e, "Luz");
        if (!z || (j->jugando && e->oculta) || lejos_de(j, e->pos) > LEJOS)
            continue;
        LuzViva *l = &luces[nluces++];
        l->p[0] = e->pos[0];
        l->p[1] = e->pos[1] + z->altura;
        l->p[2] = e->pos[2];
        memcpy(l->color, z->color, 12);
        l->alcance = z->alcance;
        l->fuerza = z->fuerza * (z->titila ? titileo(j->t, ambiente_azar(e->pos[0], e->pos[2]) * 50) : 1);
    }
}

static void sumar(const float p[3], float c[3], float d[3])
{
    for (int i = 0; p && i < nluces; i++) {
        const LuzViva *l = &luces[i];
        float v[3] = {l->p[0] - p[0], l->p[1] - p[1] - 0.6f, l->p[2] - p[2]};
        float r = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) + 1e-4f, k = 1 - r / (l->alcance * 1.25f);
        if (k <= 0)
            continue;
        k *= l->fuerza;
        for (int a = 0; a < 3; a++) {
            c[a] += l->color[a] * k;
            d[a] += v[a] / r * k;
        }
    }
}

void ambiente_personaje(const float p[3])
{
    float c[3] = {0, 0, 0}, d[3] = {0, 0, 0};
    sumar(p, c, d);
    modelo_luz_punto(c, d);
}

void ambiente_hacia(const float p[3], float d[3])
{
    float c[3] = {0, 0, 0};
    d[0] = d[1] = d[2] = 0;
    sumar(p, c, d);
}

/* ---- el charco de luz en el piso: multiplica lo pintado, así se ve la tierra y no una mancha encima ---- */
static void medir(Luz *z, const Entidad *e, Juego *j)
{
    if (z->donde[3] == z->alcance && !memcmp(z->donde, e->pos, 12))
        return;
    memcpy(z->donde, e->pos, 12);
    z->donde[3] = z->alcance;
    for (int k = 0; k < NG * NG; k++) {
        Piso p;
        float x = e->pos[0] + ((k % NG) * 2.0f / (NG - 1) - 1) * z->alcance, q = e->pos[2] + ((k / NG) * 2.0f / (NG - 1) - 1) * z->alcance;
        z->y[k] = juego_suelo(j, x, q, &p) && fabsf(p.y - e->pos[1]) < 1 ? p.y : e->pos[1];
    }
}

static void charco(Luz *z, const Entidad *e, Juego *j, float k)
{
    enum { N = (NG - 1) * (NG - 1) * 6 };
    static const unsigned char q[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};
    medir(z, e, j);
    Vert *v = rend_temp(N * (int)sizeof(Vert));
    int n = 0;
    float r = z->alcance * (0.94f + 0.06f * k);
    for (int a = 0; a < NG - 1; a++)
        for (int b = 0; b < NG - 1; b++)
            for (int t = 0; t < 6; t++) {
                int x = b + q[t][0], y = a + q[t][1];
                float u = (float)x / (NG - 1), w = (float)y / (NG - 1);
                v[n++] = (Vert){u, w, rgba(0.5f, 0.5f, 0.5f, 1), e->pos[0] + (u * 2 - 1) * r, z->y[y * NG + x] + 0.05f,
                                e->pos[2] + (w * 2 - 1) * r};
            }
    rend_listo(v, N * (int)sizeof(Vert));
    rend_triangulos(v, N, NULL, N, R_MULTIPLICAR | R_AMBAS_CARAS | R_SIN_ESCRIBIR_Z);
}

void ambiente_encima(Juego *j)
{
    Mat4 id = m4_identidad();
    rend_modelo(&id);
    for (int i = 0, van = 0; i < j->escena->n && van < MAX_LUCES; i++) {
        Entidad *e = &j->escena->ent[i];
        Luz *z = entidad_comp(e, "Luz");
        const RTex *t;
        if (!z || !z->piso || (j->jugando && e->oculta) || lejos_de(j, e->pos) > 22 || !(t = ambiente_textura(z->modelo_fx, "charco")))
            continue;
        rend_textura(t);
        charco(z, e, j, z->titila ? titileo(j->t, ambiente_azar(e->pos[0], e->pos[2]) * 50) : 1);
        van++;
    }
    ambiente_extra(j);
}

static void luz_def(void *d)
{
    *(Luz *)d = (Luz){.modelo_fx = "ambiente_fx", .color = {1, 0.55f, 0.22f}, .alcance = 5, .altura = 2.3f, .fuerza = 0.75f,
                      .titila = 1, .piso = 1, .donde = {0, 0, 0, -1}};
}
static void luz_ini(Entidad *e, void *d, Juego *j) { (void)e; (void)j; ((Luz *)d)->donde[3] = -1; }
const TipoComp COMP_LUZ = {"Luz", "Alumbra el piso y los modelos animados que tenga cerca",
                           sizeof(Luz), C_LUZ, 7, luz_def, luz_ini, NULL, NULL};
