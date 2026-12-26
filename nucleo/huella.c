/* Corta el modelo con planos horizontales a la altura del cuerpo y marca los cuadritos por donde
   pasan esas rayas. herramientas/huella.py hace la misma cuenta: si cambia una, cambiar la otra. */
#include <math.h>
#include <stdlib.h>
#include "huella.h"
#include "modelo.h"

#define CORTES 5
#define LADO_MAX 512

static void raya(Huella *h, float ax, float az, float bx, float bz)
{
    int n = (int)(hypotf(bx - ax, bz - az) / (h->paso * 0.5f)) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n;
        int x = (int)((ax + (bx - ax) * t - h->x0) / h->paso), z = (int)((az + (bz - az) * t - h->z0) / h->paso);
        if (x >= 0 && z >= 0 && x < h->nx && z < h->nz)
            h->lleno[z * h->nx + x] = 1;
    }
}

static Huella *hacer(const Modelo *m, float escala, float desde)
{
    Huella *h = calloc(1, sizeof(Huella));
    h->paso = HUELLA_PASO / escala;
    h->x0 = m->min[0] - h->paso;
    h->z0 = m->min[2] - h->paso;
    h->nx = (int)((m->max[0] - m->min[0]) / h->paso) + 3;
    h->nz = (int)((m->max[2] - m->min[2]) / h->paso) + 3;
    if (h->nx > LADO_MAX || h->nz > LADO_MAX) {
        free(h);
        return NULL;
    }
    h->lleno = calloc(h->nx * h->nz, 1);
    for (int k = 0; k < m->nmallas; k++) {
        const MallaMod *s = &m->malla[k];
        if (s->fijo < 0 || (s->flags & (MM_MULTIPLICAR | MM_AGUA)))
            continue;
        const float *a = m->reposo + s->fijo * 12;
        for (int i = 0; i + 2 < s->ni; i += 3) {
            float p[3][3];
            for (int v = 0; v < 3; v++) {
                const float *o = s->v[s->idx[i + v]].p;
                for (int f = 0; f < 3; f++)
                    p[v][f] = a[f * 4] * o[0] + a[f * 4 + 1] * o[1] + a[f * 4 + 2] * o[2] + a[f * 4 + 3];
            }
            for (int c = 0; c < CORTES; c++) {
                float y = (desde + (HUELLA_A - desde) * c / (CORTES - 1)) / escala, q[2][2];
                int n = 0;
                for (int v = 0; v < 3 && n < 2; v++) {
                    const float *u = p[v], *w = p[(v + 1) % 3];
                    if ((u[1] < y) == (w[1] < y))
                        continue;
                    float t = (y - u[1]) / (w[1] - u[1]);
                    q[n][0] = u[0] + (w[0] - u[0]) * t;
                    q[n++][1] = u[2] + (w[2] - u[2]) * t;
                }
                if (n == 2)
                    raya(h, q[0][0], q[0][1], q[1][0], q[1][1]);
            }
        }
    }
    return h;
}

const Huella *huella_de(Modelo *m, float escala, float desde)
{
    if (!m->huella_hecha) {
        m->huella_hecha = 1;
        m->huella = hacer(m, escala, desde);
    }
    return m->huella;
}

void huella_liberar(Huella *h)
{
    if (h)
        free(h->lleno);
    free(h);
}

int huella_toca(const Huella *h, float x, float z, float r)
{
    x = (x - h->x0) / h->paso;                   /* en cuadritos */
    z = (z - h->z0) / h->paso;
    r /= h->paso;
    int x0 = (int)floorf(x - r), x1 = (int)floorf(x + r), z0 = (int)floorf(z - r), z1 = (int)floorf(z + r);
    if (x1 < 0 || z1 < 0 || x0 >= h->nx || z0 >= h->nz)
        return 0;
    for (int b = z0 < 0 ? 0 : z0; b <= z1 && b < h->nz; b++)
        for (int a = x0 < 0 ? 0 : x0; a <= x1 && a < h->nx; a++) {
            if (!h->lleno[b * h->nx + a])
                continue;
            float dx = x - fmaxf(a, fminf(x, a + 1)), dz = z - fmaxf(b, fminf(z, b + 1));
            if (dx * dx + dz * dz < r * r)
                return 1;
        }
    return 0;
}
