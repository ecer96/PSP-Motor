/* Forma: cubo, esfera, cilindro o plano de un color, con el mismo toon y contorno que los
   modelos (como los objetos 3D de Unity). Se apoya en el suelo: va de y = 0 a y = 1 y la
   entidad la escala. */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "../ganchos.h"
#include "../juego.h"
#include "../plat.h"
#include "../toon.h"

enum { F_CUBO, F_ESFERA, F_CILINDRO, F_PLANO, NUM_FORMAS };
#define MAX_V 260
#define MAX_I 1200
#define CONTORNO_FORMA 0.02f

typedef struct {
    int forma;
    float color[3];
    int contorno;
} Forma;

static const Campo C_FORMA[] = {
    {"forma", CT_INT, offsetof(Forma, forma), 0, NUM_FORMAS - 1, "cubo\0esfera\0cilindro\0plano\0"},
    {"color", CT_COLOR, offsetof(Forma, color), 0, 0, NULL},
    {"contorno", CT_BOOL, offsetof(Forma, contorno), 0, 0, NULL},
};

typedef struct {
    float p[MAX_V][3], n[MAX_V][3];
    unsigned short *idx;
    int nv, ni;
} Malla;

static Malla mallas[NUM_FORMAS];
static unsigned short idx_mem[NUM_FORMAS][MAX_I];

static int vert(Malla *m, float x, float y, float z, float nx, float ny, float nz)
{
    float *p = m->p[m->nv], *n = m->n[m->nv];
    p[0] = x; p[1] = y; p[2] = z;
    n[0] = nx; n[1] = ny; n[2] = nz;
    return m->nv++;
}

/* Triángulo con la cara hacia afuera (le da la vuelta si quedó al revés). */
static void tri(Malla *m, int a, int b, int c)
{
    const float *A = m->p[a], *B = m->p[b], *C = m->p[c];
    float u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, v[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
    float cr[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const float *n = m->n[a];
    int al_reves = cr[0] * n[0] + cr[1] * n[1] + cr[2] * n[2] < 0;
    m->idx[m->ni++] = (unsigned short)a;
    m->idx[m->ni++] = (unsigned short)(al_reves ? c : b);
    m->idx[m->ni++] = (unsigned short)(al_reves ? b : c);
}

static void cara(Malla *m, const float o[3], const float u[3], const float v[3], const float n[3])
{
    int k[4];
    for (int i = 0; i < 4; i++) {
        float a = (i == 1 || i == 2) ? 1.0f : 0.0f, b = i >= 2 ? 1.0f : 0.0f;
        k[i] = vert(m, o[0] + u[0] * a + v[0] * b, o[1] + u[1] * a + v[1] * b, o[2] + u[2] * a + v[2] * b,
                    n[0], n[1], n[2]);
    }
    tri(m, k[0], k[1], k[2]);
    tri(m, k[0], k[2], k[3]);
}

static void armar_mallas(void)
{
    for (int f = 0; f < NUM_FORMAS; f++)
        mallas[f].idx = idx_mem[f];
    /* cubo: 6 caras planas */
    Malla *m = &mallas[F_CUBO];
    for (int eje = 0; eje < 3; eje++)
        for (int lado = 0; lado < 2; lado++) {
            float o[3] = {-0.5f, 0, -0.5f}, u[3] = {0}, v[3] = {0}, n[3] = {0};
            int a = (eje + 1) % 3, b = (eje + 2) % 3;
            u[a] = 1; v[b] = 1;
            n[eje] = lado ? 1.0f : -1.0f;
            if (lado)
                o[eje] += 1;
            cara(m, o, u, v, n);
        }
    /* esfera: 8 anillos × 12 */
    m = &mallas[F_ESFERA];
    enum { AN = 8, SEG = 12 };
    for (int r = 0; r <= AN; r++)
        for (int s = 0; s <= SEG; s++) {
            float th = (float)r / AN * 3.14159265f, ph = (float)s / SEG * 6.2831853f;
            float nx = sinf(th) * cosf(ph), ny = cosf(th), nz = sinf(th) * sinf(ph);
            vert(m, nx * 0.5f, 0.5f + ny * 0.5f, nz * 0.5f, nx, ny, nz);
        }
    for (int r = 0; r < AN; r++)
        for (int s = 0; s < SEG; s++) {
            int a = r * (SEG + 1) + s, b = a + SEG + 1;
            if (r > 0) tri(m, a, b, a + 1);
            if (r < AN - 1) tri(m, a + 1, b, b + 1);
        }
    /* cilindro: costado liso y dos tapas */
    m = &mallas[F_CILINDRO];
    for (int s = 0; s <= SEG; s++) {
        float ph = (float)s / SEG * 6.2831853f, x = cosf(ph), z = sinf(ph);
        vert(m, x * 0.5f, 0, z * 0.5f, x, 0, z);
        vert(m, x * 0.5f, 1, z * 0.5f, x, 0, z);
    }
    for (int s = 0; s < SEG; s++) {
        int a = s * 2;
        tri(m, a, a + 1, a + 2);
        tri(m, a + 1, a + 3, a + 2);
    }
    for (int tapa = 0; tapa < 2; tapa++) {
        float y = (float)tapa, ny = tapa ? 1.0f : -1.0f;
        int c = vert(m, 0, y, 0, 0, ny, 0), primero = m->nv;
        for (int s = 0; s <= SEG; s++) {
            float ph = (float)s / SEG * 6.2831853f;
            vert(m, cosf(ph) * 0.5f, y, sinf(ph) * 0.5f, 0, ny, 0);
        }
        for (int s = 0; s < SEG; s++)
            tri(m, c, primero + s, primero + s + 1);
    }
    /* plano: 1 × 1 en el suelo */
    m = &mallas[F_PLANO];
    float o[3] = {-0.5f, 0, -0.5f}, u[3] = {1, 0, 0}, v[3] = {0, 0, 1}, n[3] = {0, 1, 0};
    cara(m, o, u, v, n);
    for (int f = 0; f < NUM_FORMAS; f++)
        plat_cache(mallas[f].idx, mallas[f].ni * 2);
}

static void forma_def(void *d)
{
    Forma *f = d;
    f->forma = F_CUBO;
    f->color[0] = 0.85f; f->color[1] = 0.80f; f->color[2] = 0.72f;
    f->contorno = 1;
}

static void forma_dibujar(Entidad *e, void *d, Juego *j)
{
    (void)j;
    Forma *f = d;
    if (!mallas[0].ni)
        armar_mallas();
    if (f->forma < 0 || f->forma >= NUM_FORMAS)
        return;
    const Malla *m = &mallas[f->forma];
    Mat4 M = entidad_matriz(e);
    int bytes = m->nv * (int)sizeof(Vert), borde = f->contorno && f->forma != F_PLANO;
    Vert *v = rend_temp(bytes), *c = borde ? rend_temp(bytes) : NULL;
    const float *dia = dia_luz();              /* nublado, más oscuro */
    unsigned int oscuro = rgba(0.09f * 0.5f, 0.045f * 0.5f, 0.03f * 0.5f, 1.0f);
    for (int i = 0; i < m->nv; i++) {
        float p[3], n[3], ne[3];
        m4_punto(&M, m->p[i], p);
        for (int k = 0; k < 3; k++)                /* normal bien aunque la escala no sea pareja */
            ne[k] = m->n[i][k] / (e->esc[k] * e->esc[k] + 1e-6f);
        m4_dir(&M, ne, n);
        float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-9f, t[3];
        n[0] /= l; n[1] /= l; n[2] /= l;
        toon_banda(n[0] * TOON_SOL[0] + n[1] * TOON_SOL[1] + n[2] * TOON_SOL[2], TOON_MEDIO_PROP, t);
        v[i] = (Vert){0.5f, 0.5f, rgba(f->color[0] * t[0] * dia[0] * 0.5f, f->color[1] * t[1] * dia[1] * 0.5f, f->color[2] * t[2] * dia[2] * 0.5f, 1),
                      p[0], p[1], p[2]};
        if (c)
            c[i] = (Vert){0.5f, 0.5f, oscuro, p[0] + n[0] * CONTORNO_FORMA, p[1] + n[1] * CONTORNO_FORMA,
                          p[2] + n[2] * CONTORNO_FORMA};
    }
    rend_listo(v, bytes);
    Mat4 id = m4_identidad();
    rend_modelo(&id);
    rend_textura(NULL);
    rend_triangulos(v, m->nv, m->idx, m->ni, f->forma == F_PLANO ? R_AMBAS_CARAS : 0);
    if (c) {
        rend_listo(c, bytes);
        rend_triangulos(c, m->nv, m->idx, m->ni, R_CARAS_ATRAS);
    }
}

const TipoComp COMP_FORMA = {"Forma", "Cubo, esfera, cilindro o plano de un color (escálalo con la entidad)",
                             sizeof(Forma), C_FORMA, 3, forma_def, NULL, NULL, forma_dibujar};
