/* Adornos: la lista de cada escena y su archivo. El dibujo está en matas_ver.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "matas.h"
#include "plat.h"

Matas matas = {.lejos = 28};

void matas_vaciar(void)
{
    matas_rehacer();
    for (int k = 0; k < matas.n; k++)
        free(matas.c[k].m);
    memset(&matas, 0, sizeof(matas));
    matas.lejos = 28;
}

int matas_clase(const char *modelo, const char *malla)
{
    for (int k = 0; k < matas.n; k++)
        if (!strcmp(matas.c[k].modelo, modelo) && !strcmp(matas.c[k].malla, malla))
            return k;
    if (matas.n == MATAS_CLASES || !modelo[0])
        return -1;
    ClaseMata *c = &matas.c[matas.n];
    memset(c, 0, sizeof(*c));
    snprintf(c->modelo, sizeof(c->modelo), "%s", modelo);
    snprintf(c->malla, sizeof(c->malla), "%s", malla);
    return matas.n++;
}

void matas_quitar_clase(int k)
{
    if (k < 0 || k >= matas.n)
        return;
    matas_rehacer();
    free(matas.c[k].m);
    memmove(&matas.c[k], &matas.c[k + 1], (matas.n - k - 1) * sizeof(ClaseMata));
    matas.n--;
}

int matas_poner(int k, Mata m)
{
    ClaseMata *c = &matas.c[k];
    if (c->n == c->cap) {
        int cap = c->cap ? c->cap * 2 : 64;
        Mata *nueva = realloc(c->m, cap * sizeof(Mata));
        if (!nueva)
            return 0;
        c->m = nueva;
        c->cap = cap;
    }
    c->m[c->n++] = m;
    return 1;
}

/* matas 1 / lejos metros / clase modelo malla / x z giro esc (una por renglón) */
char *matas_a_texto(int con_vacias)
{
    size_t tam = 64;
    for (int k = 0; k < matas.n; k++)
        tam += 100 + (size_t)matas.c[k].n * 28;
    char *t = malloc(tam);
    if (!t)
        return NULL;
    size_t u = snprintf(t, tam, "matas 1\nlejos %d\n", (int)(matas.lejos + 0.5f));
    for (int k = 0; k < matas.n; k++) {
        const ClaseMata *c = &matas.c[k];
        if (!c->n && !con_vacias)
            continue;
        u += snprintf(t + u, tam - u, "clase %s %s\n", c->modelo, c->malla);
        for (int i = 0; i < c->n; i++)
            u += snprintf(t + u, tam - u, "%d %d %d %d\n", c->m[i].x, c->m[i].z, c->m[i].giro, c->m[i].esc);
    }
    return t;
}

int matas_de_texto(const char *t)
{
    int k = -1, total = 0;
    matas_vaciar();
    if (strncmp(t, "matas 1", 7) != 0)
        return 0;
    while ((t = strchr(t, '\n')) && *++t) {
        if (!strncmp(t, "lejos ", 6)) {
            matas.lejos = strtof(t + 6, NULL);
        } else if (!strncmp(t, "clase ", 6)) {
            char modelo[MAX_TEXTO] = "", malla[32] = "";
            sscanf(t + 6, "%47[^ \n]", modelo);
            const char *r = t + 6 + strlen(modelo);
            if (*r == ' ')
                sscanf(r + 1, "%31[^\r\n]", malla);
            k = matas_clase(modelo, malla);
        } else if (k >= 0 && (*t == '-' || (*t >= '0' && *t <= '9'))) {
            int v[4];                                /* strtol: sscanf con miles de renglones es lento en la PSP */
            char *s = (char *)t;
            for (int i = 0; i < 4; i++)
                v[i] = (int)strtol(s, &s, 10);
            total += matas_poner(k, (Mata){(short)v[0], (short)v[1], (short)v[2], (short)v[3]});
        }
    }
    return total;
}

static void archivo(const char *escena, char *r, int tam)
{
    snprintf(r, tam, "%s", escena);
    char *p = strrchr(r, '.');
    if (p)
        *p = 0;
    int n = (int)strlen(r);
    snprintf(r + n, tam - n, ".matas");
}

int matas_abrir(const char *escena)
{
    char r[512];
    unsigned char *d;
    archivo(escena, r, sizeof(r));
    matas_vaciar();
    int n = plat_leer(r, &d);
    if (n < 0)
        return 0;
    char *t = malloc(n + 1);
    int total = 0;
    if (t) {
        memcpy(t, d, n);
        t[n] = 0;
        total = matas_de_texto(t);
        free(t);
    }
    free(d);
    return total;
}

int matas_guardar(const char *escena)
{
    char r[512], tmp[520];
    int total = 0;
    archivo(escena, r, sizeof(r));
    for (int k = 0; k < matas.n; k++)
        total += matas.c[k].n;
    if (!total) {
        remove(r);
        return 0;
    }
    snprintf(tmp, sizeof(tmp), "%s.tmp", r);
    char *t = matas_a_texto(0);
    FILE *f = t ? fopen(tmp, "wb") : NULL;
    int bien = f && fputs(t, f) >= 0;
    if (f && fclose(f) != 0)
        bien = 0;
    free(t);
    return bien && rename(tmp, r) == 0 ? total : -1;
}
