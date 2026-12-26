/* Agua de los ríos: la lista, su archivo y a qué altura está. El dibujo está en agua_ver.c. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "agua.h"
#include "plat.h"

#define LARGO 8                                      /* tramos por trozo: cada trozo se descarta entero si no se ve */

const float agua_lado[AGUA_PUNTOS] = {-1, -0.72f, -0.38f, 0, 0.38f, 0.72f, 1};
Rio *agua_rios;
TrozoAgua *agua_trozos;
int agua_nrios, agua_ntrozos;
static int partido;

static void soltar_trozos(void)
{
    for (int i = 0; i < agua_ntrozos; i++) {
        free(agua_trozos[i].v[0]);
        free(agua_trozos[i].v[1]);
    }
    free(agua_trozos);
    agua_trozos = NULL;
    agua_ntrozos = partido = 0;
}

void agua_vaciar(void)
{
    soltar_trozos();
    for (int i = 0; i < agua_nrios; i++)
        free(agua_rios[i].c);
    free(agua_rios);
    agua_rios = NULL;
    agua_nrios = 0;
}

int agua_rio(float corriente)
{
    Rio *mas = realloc(agua_rios, (agua_nrios + 1) * sizeof(Rio));
    if (!mas)
        return 0;
    agua_rios = mas;
    agua_rios[agua_nrios++] = (Rio){NULL, 0, 0, corriente};
    return 1;
}

int agua_corte(CorteAgua c)
{
    if (!agua_nrios)
        return 0;
    Rio *r = &agua_rios[agua_nrios - 1];
    if (r->n == r->cap) {
        int cap = r->cap ? r->cap * 2 : 32;
        CorteAgua *mas = realloc(r->c, cap * sizeof(CorteAgua));
        if (!mas)
            return 0;
        r->c = mas;
        r->cap = cap;
    }
    r->c[r->n++] = c;
    if (partido)
        soltar_trozos();
    return 1;
}

void agua_punto(const CorteAgua *c, int k, float p[3])
{
    p[0] = (c->x + c->dx * agua_lado[k]) * 0.01f;
    p[1] = c->y * 0.01f;
    p[2] = (c->z + c->dz * agua_lado[k]) * 0.01f;
}

void agua_trozar(void)
{
    if (partido)
        return;
    soltar_trozos();
    int n = 0;
    for (int i = 0; i < agua_nrios; i++)
        n += agua_rios[i].n > 1 ? (agua_rios[i].n - 2) / LARGO + 1 : 0;
    agua_trozos = n ? calloc(n, sizeof(TrozoAgua)) : NULL;
    if (n && !agua_trozos)
        return;
    partido = 1;
    for (int i = 0; i < agua_nrios; i++)
        for (int de = 0; de + 1 < agua_rios[i].n; de += LARGO) {
            TrozoAgua *t = &agua_trozos[agua_ntrozos++];
            const int queda = agua_rios[i].n - de;
            t->rio = i;
            t->de = de;
            t->n = queda < LARGO + 1 ? queda : LARGO + 1;            /* el último corte es el primero del que sigue */
            for (int e = 0; e < 3; e++) {
                t->min[e] = 1e9f;
                t->max[e] = -1e9f;
            }
            for (int a = 0; a < t->n; a++)
                for (int k = 0; k < AGUA_PUNTOS; k += AGUA_PUNTOS - 1) {
                    float p[3];
                    agua_punto(&agua_rios[i].c[de + a], k, p);
                    for (int e = 0; e < 3; e++) {
                        t->min[e] = fminf(t->min[e], p[e]);
                        t->max[e] = fmaxf(t->max[e], p[e]);
                    }
                }
        }
}

static int en_triangulo(const float *a, const float *b, const float *c, float x, float z, float *y)
{
    const float d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
    if (fabsf(d) < 1e-9f)
        return 0;
    const float u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / d,
                v = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / d;
    if (u < -1e-4f || v < -1e-4f || u + v > 1.0001f)
        return 0;
    *y = u * a[1] + v * b[1] + (1 - u - v) * c[1];
    return 1;
}

int agua_nivel(float x, float z, float *y)
{
    int hay = 0;
    agua_trozar();
    for (int i = 0; i < agua_ntrozos; i++) {
        const TrozoAgua *t = &agua_trozos[i];
        if (x < t->min[0] || x > t->max[0] || z < t->min[2] || z > t->max[2])
            continue;
        const CorteAgua *c = agua_rios[t->rio].c + t->de;
        for (int a = 0; a + 1 < t->n; a++) {
            float p[4][3], alto;
            agua_punto(&c[a], 0, p[0]);
            agua_punto(&c[a], AGUA_PUNTOS - 1, p[1]);
            agua_punto(&c[a + 1], 0, p[2]);
            agua_punto(&c[a + 1], AGUA_PUNTOS - 1, p[3]);
            if ((en_triangulo(p[0], p[1], p[2], x, z, &alto) || en_triangulo(p[1], p[3], p[2], x, z, &alto)) && (!hay || alto > *y)) {
                *y = alto;
                hay = 1;
            }
        }
    }
    return hay;
}

/* agua 1 / rio corriente(cm/s) / un corte por renglón: x z y dx dz y lo hondo en cada punto */
char *agua_a_texto(void)
{
    size_t tam = 32, u;
    for (int i = 0; i < agua_nrios; i++)
        tam += 32 + (size_t)agua_rios[i].n * (5 + AGUA_PUNTOS) * 7;
    char *t = malloc(tam);
    if (!t)
        return NULL;
    u = snprintf(t, tam, "agua 1\n");
    for (int i = 0; i < agua_nrios; i++) {
        u += snprintf(t + u, tam - u, "rio %d\n", (int)lroundf(agua_rios[i].corriente * 100));
        for (int a = 0; a < agua_rios[i].n; a++) {
            const CorteAgua *c = &agua_rios[i].c[a];
            u += snprintf(t + u, tam - u, "%d %d %d %d %d", c->x, c->z, c->y, c->dx, c->dz);
            for (int k = 0; k < AGUA_PUNTOS; k++)
                u += snprintf(t + u, tam - u, " %d", c->hondo[k]);
            u += snprintf(t + u, tam - u, "\n");
        }
    }
    return t;
}

int agua_de_texto(const char *t)
{
    agua_vaciar();
    if (strncmp(t, "agua 1", 6) != 0)
        return 0;
    while ((t = strchr(t, '\n')) && *++t) {
        if (!strncmp(t, "rio ", 4)) {
            if (!agua_rio(strtol(t + 4, NULL, 10) * 0.01f))
                break;
        } else if (*t == '-' || (*t >= '0' && *t <= '9')) {
            short v[5 + AGUA_PUNTOS];
            char *s = (char *)t;
            for (int i = 0; i < 5 + AGUA_PUNTOS; i++)
                v[i] = (short)strtol(s, &s, 10);
            CorteAgua c = {v[0], v[1], v[2], v[3], v[4], {0}};
            memcpy(c.hondo, v + 5, sizeof(c.hondo));
            agua_corte(c);
        }
    }
    return agua_nrios;
}

static void archivo(const char *escena, char *r, int tam)
{
    snprintf(r, tam, "%s", escena);
    char *p = strrchr(r, '.');
    if (p)
        *p = 0;
    int n = (int)strlen(r);
    snprintf(r + n, tam - n, ".agua");
}

int agua_abrir(const char *escena)
{
    char r[512];
    unsigned char *d;
    archivo(escena, r, sizeof(r));
    agua_vaciar();
    int n = plat_leer(r, &d);
    if (n < 0)
        return 0;
    char *t = malloc(n + 1);
    if (t) {
        memcpy(t, d, n);
        t[n] = 0;
        agua_de_texto(t);
        free(t);
    }
    free(d);
    return agua_nrios;
}

int agua_guardar(const char *escena)
{
    char r[512], tmp[520];
    archivo(escena, r, sizeof(r));
    if (!agua_nrios) {
        remove(r);
        return 0;
    }
    snprintf(tmp, sizeof(tmp), "%s.tmp", r);
    char *t = agua_a_texto();
    FILE *f = t ? fopen(tmp, "wb") : NULL;
    int bien = f && fputs(t, f) >= 0;
    if (f && fclose(f) != 0)
        bien = 0;
    free(t);
    return bien && rename(tmp, r) == 0 ? agua_nrios : -1;
}
