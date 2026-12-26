#include <string.h>
#include "sombra.h"
#include "ambiente.h"

#define MAX_SOMBRAS 160

static struct { const Vert *v; const unsigned short *idx; int nv, ni; Mat4 m; } lista[MAX_SOMBRAS];
static int n, activa;
static Mat4 aplasta;

void sombra_empezar(const float q[3], const float nor[3], const float luz[3])
{
    activa = q != NULL;
    if (!activa)
        return;
    float nl = nor[0] * luz[0] + nor[1] * luz[1] + nor[2] * luz[2], nq = nor[0] * q[0] + nor[1] * q[1] + nor[2] * q[2];
    nl = nl < 0.3f ? 0.3f : nl;
    aplasta = m4_identidad();                    /* p - luz · (n·(p - q)) / (n·luz) */
    for (int c = 0; c < 3; c++)
        for (int f = 0; f < 3; f++)
            aplasta.m[c * 4 + f] -= luz[f] * nor[c] / nl;
    for (int f = 0; f < 3; f++)
        aplasta.m[12 + f] = luz[f] * nq / nl;
}

void sombra_anotar(const Vert *v, int nv, const unsigned short *idx, int ni, const Mat4 *mundo)
{
    if (!activa || n == MAX_SOMBRAS)
        return;
    lista[n].v = v;
    lista[n].idx = idx;
    lista[n].nv = nv;
    lista[n].ni = ni;
    lista[n++].m = m4_mul(aplasta, *mundo);
}

void sombras_pintar(void)
{
    if (!n)
        return;
    rend_textura(NULL);
    rend_sombra_fuerza = sol_sombra();
    rend_sombras(1);
    for (int i = 0; i < n; i++) {
        rend_modelo(&lista[i].m);
        rend_triangulos(lista[i].v, lista[i].nv, lista[i].idx, lista[i].ni, R_MEZCLA | R_AMBAS_CARAS | R_SIN_ESCRIBIR_Z | R_SIN_NIEBLA);
    }
    rend_sombras(0);
    n = 0;
}
