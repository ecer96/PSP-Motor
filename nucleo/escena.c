#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "escena.h"
#include "plat.h"

/* ---------------- recursos ---------------- */
#define MAX_MODELOS 64
static char carpeta[256] = ".";
static struct { char nombre[MAX_TEXTO]; Modelo *m; } cache[MAX_MODELOS];
static int ncache;

void recursos_carpeta(const char *c) { strncpy(carpeta, c, sizeof(carpeta) - 1); }
const char *recursos_dir(void) { return carpeta; }

Modelo *recursos_modelo(const char *nombre)
{
    if (!nombre[0])
        return NULL;
    for (int i = 0; i < ncache; i++)
        if (strcmp(cache[i].nombre, nombre) == 0)
            return cache[i].m;
    if (ncache == MAX_MODELOS)
        return NULL;
    char ruta[400];
    snprintf(ruta, sizeof(ruta), "%s/importado/%s.mpsp", carpeta, nombre);
    Modelo *m = modelo_cargar(ruta);
    strncpy(cache[ncache].nombre, nombre, MAX_TEXTO - 1);
    cache[ncache++].m = m;                       /* también se guarda NULL: no reintentar */
    return m;
}

void recursos_olvidar(const char *nombre)
{
    for (int i = 0; i < ncache; i++)
        if (strcmp(cache[i].nombre, nombre) == 0) {
            modelo_liberar(cache[i].m);
            cache[i] = cache[--ncache];
            return;
        }
}

void recursos_limpiar(const Escena *s)
{
    for (int i = ncache - 1; i >= 0; i--) {
        int usado = 0;
        for (int k = 0; k < s->n && !usado; k++)
            usado = strcmp(s->ent[k].modelo, cache[i].nombre) == 0;
        if (!usado) {
            modelo_liberar(cache[i].m);
            cache[i] = cache[--ncache];
        }
    }
}

int recursos_bytes(void)
{
    int b = 0;
    for (int i = 0; i < ncache; i++)
        if (cache[i].m)
            b += cache[i].m->bytes;
    return b;
}

/* ---------------- entidades ---------------- */
void escena_iniciar(Escena *s)
{
    memset(s, 0, sizeof(*s));
    s->cielo[0] = 0.62f; s->cielo[1] = 0.78f; s->cielo[2] = 0.95f;
    s->niebla[0] = 22.0f; s->niebla[1] = 60.0f;
    s->luz[0] = s->luz[1] = s->luz[2] = 1.0f;
}

static void soltar(Entidad *e)
{
    for (int i = 0; i < e->ncomp; i++)
        free(e->comp[i].d);
    e->ncomp = 0;
    free(e->crudo);
    e->crudo = NULL;
}

void escena_vaciar(Escena *s)
{
    for (int i = 0; i < s->n; i++)
        soltar(&s->ent[i]);
    free(s->ent);
    float c[3], f[2];
    memcpy(c, s->cielo, 12);
    memcpy(f, s->niebla, 8);
    escena_iniciar(s);
    memcpy(s->cielo, c, 12);
    memcpy(s->niebla, f, 8);
}

Entidad *escena_agregar(Escena *s, const char *nombre)
{
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 16;
        s->ent = realloc(s->ent, s->cap * sizeof(Entidad));
    }
    Entidad *e = &s->ent[s->n++];
    memset(e, 0, sizeof(*e));
    snprintf(e->nombre, MAX_TEXTO, "%s", nombre);
    e->esc[0] = e->esc[1] = e->esc[2] = 1.0f;
    pose_iniciar(&e->pose);
    return e;
}

void escena_quitar(Escena *s, int i)
{
    if (i < 0 || i >= s->n)
        return;
    soltar(&s->ent[i]);
    memmove(&s->ent[i], &s->ent[i + 1], (s->n - i - 1) * sizeof(Entidad));
    s->n--;
}

Entidad *escena_buscar(Escena *s, const char *nombre)
{
    for (int i = 0; i < s->n; i++)
        if (strcmp(s->ent[i].nombre, nombre) == 0)
            return &s->ent[i];
    return NULL;
}

Entidad *escena_duplicar(Escena *s, int i)
{
    Entidad copia = s->ent[i];
    Entidad *e = escena_agregar(s, copia.nombre);
    int n = e - s->ent;
    copia = s->ent[i];                           /* el realloc pudo mover el arreglo */
    *e = copia;
    for (int k = 0; k < e->ncomp; k++) {
        void *d = malloc(e->comp[k].tipo->tam);
        memcpy(d, copia.comp[k].d, e->comp[k].tipo->tam);
        e->comp[k].d = d;
    }
    if (copia.crudo)
        e->crudo = strdup(copia.crudo);
    (void)n;
    return e;
}

void entidad_modelo(Entidad *e, const char *modelo)
{
    strncpy(e->modelo, modelo, MAX_TEXTO - 1);
    e->mod = recursos_modelo(modelo);
    pose_iniciar(&e->pose);
}

void *entidad_agregar_comp(Entidad *e, const TipoComp *t)
{
    if (e->ncomp == MAX_COMPS || !t)
        return NULL;
    void *d = calloc(1, t->tam);
    if (t->defecto)
        t->defecto(d);
    e->comp[e->ncomp].tipo = t;
    e->comp[e->ncomp++].d = d;
    return d;
}

void entidad_quitar_comp(Entidad *e, int i)
{
    if (i < 0 || i >= e->ncomp)
        return;
    free(e->comp[i].d);
    memmove(&e->comp[i], &e->comp[i + 1], (e->ncomp - i - 1) * sizeof(Comp));
    e->ncomp--;
}

void *entidad_comp(Entidad *e, const char *tipo)
{
    for (int i = 0; i < e->ncomp; i++)
        if (strcmp(e->comp[i].tipo->nombre, tipo) == 0)
            return e->comp[i].d;
    return NULL;
}

Mat4 entidad_matriz(const Entidad *e)
{
    return m4_trs(e->pos, e->rot, e->esc);
}

void entidad_animar(Entidad *e, const char *anim, int bucle, int reiniciar, float dt)
{
    if (!e->mod)
        return;
    int a = modelo_anim(e->mod, anim);
    if (a < 0)
        return;
    pose_animar(&e->pose, e->mod, a, bucle, reiniciar, dt);
    e->anim_puesta = 1;
}

/* ---------------- texto .escena ----------------
   escena 1
   cielo r g b
   niebla inicio fin
   entidad <nombre>
     modelo <nombre>
     pos x y z / rot x y z / esc x y z
     comp <Tipo> campo=valor campo=valor
   fin                                                     */

typedef struct { char *p; int n, cap; } Buf;

static void put(Buf *b, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void put(Buf *b, const char *fmt, ...)
{
    va_list ap;
    for (;;) {
        va_start(ap, fmt);
        int k = vsnprintf(b->p + b->n, b->cap - b->n, fmt, ap);
        va_end(ap);
        if (k < b->cap - b->n) {
            b->n += k;
            return;
        }
        b->cap = b->cap * 2 + k + 256;
        b->p = realloc(b->p, b->cap);
    }
}

char *escena_a_texto(const Escena *s)
{
    Buf b = {malloc(1024), 0, 1024};
    b.p[0] = 0;
    put(&b, "escena 1\ncielo %.3f %.3f %.3f\nniebla %.2f %.2f\n", s->cielo[0], s->cielo[1],
        s->cielo[2], s->niebla[0], s->niebla[1]);
    if (s->luz[0] != 1 || s->luz[1] != 1 || s->luz[2] != 1)
        put(&b, "luz %.3f %.3f %.3f\n", s->luz[0], s->luz[1], s->luz[2]);
    for (int i = 0; i < s->n; i++) {
        const Entidad *e = &s->ent[i];
        put(&b, "\nentidad %s\n", e->nombre);
        if (e->modelo[0])
            put(&b, "  modelo %s\n", e->modelo);
        if (e->prefab[0])
            put(&b, "  prefab %s\n", e->prefab);
        put(&b, "  pos %.4f %.4f %.4f\n  rot %.3f %.3f %.3f\n  esc %.4f %.4f %.4f\n", e->pos[0],
            e->pos[1], e->pos[2], e->rot[0], e->rot[1], e->rot[2], e->esc[0], e->esc[1], e->esc[2]);
        for (int k = 0; k < e->ncomp; k++) {
            const TipoComp *t = e->comp[k].tipo;
            const char *d = e->comp[k].d;
            put(&b, "  comp %s", t->nombre);
            for (int c = 0; c < t->ncampos; c++) {
                const Campo *f = &t->campos[c];
                const void *v = d + f->offset;
                switch (f->tipo) {
                case CT_FLOAT: put(&b, " %s=%g", f->nombre, *(const float *)v); break;
                case CT_INT:
                case CT_BOOL: put(&b, " %s=%d", f->nombre, *(const int *)v); break;
                case CT_TEXTO: {                 /* los espacios parten el renglón: van como _ */
                    int desde = b.n;
                    put(&b, " %s=%s", f->nombre, *(const char *)v ? (const char *)v : "-");
                    while (++desde < b.n) if (b.p[desde] == ' ') b.p[desde] = '_';
                    break;
                }
                case CT_COLOR: {
                    const float *c3 = v;
                    put(&b, " %s=%.3f,%.3f,%.3f", f->nombre, c3[0], c3[1], c3[2]);
                    break;
                }
                }
            }
            put(&b, "\n");
        }
        if (e->crudo)
            put(&b, "%s", e->crudo);
        put(&b, "fin\n");
    }
    return b.p;
}

static void leer_campo(const TipoComp *t, char *d, const char *clave, const char *valor)
{
    for (int c = 0; c < t->ncampos; c++) {
        const Campo *f = &t->campos[c];
        if (strcmp(f->nombre, clave) != 0)
            continue;
        void *v = d + f->offset;
        switch (f->tipo) {
        case CT_FLOAT: *(float *)v = (float)atof(valor); break;
        case CT_INT:
        case CT_BOOL: *(int *)v = atoi(valor); break;
        case CT_TEXTO:
            strncpy(v, strcmp(valor, "-") == 0 ? "" : valor, MAX_TEXTO - 1);
            break;
        case CT_COLOR: {
            float *c3 = v;
            sscanf(valor, "%f,%f,%f", &c3[0], &c3[1], &c3[2]);
            break;
        }
        }
    }
}

int escena_de_texto(Escena *s, const char *texto)
{
    escena_vaciar(s);
    Entidad *e = NULL;
    const char *p = texto;
    char linea[1024];
    while (*p) {
        int k = 0;
        while (*p && *p != '\n' && k < (int)sizeof(linea) - 1)
            linea[k++] = *p++;
        linea[k] = 0;
        if (*p == '\n')
            p++;
        char *l = linea;
        while (*l == ' ' || *l == '\t')
            l++;
        char pal[64] = "";
        int usados = 0;
        if (sscanf(l, "%63s%n", pal, &usados) != 1)
            continue;
        char *resto = l + usados;
        while (*resto == ' ')
            resto++;
        if (strcmp(pal, "cielo") == 0)
            sscanf(resto, "%f %f %f", &s->cielo[0], &s->cielo[1], &s->cielo[2]);
        else if (strcmp(pal, "niebla") == 0)
            sscanf(resto, "%f %f", &s->niebla[0], &s->niebla[1]);
        else if (!e && strcmp(pal, "luz") == 0)
            sscanf(resto, "%f %f %f", &s->luz[0], &s->luz[1], &s->luz[2]);
        else if (strcmp(pal, "entidad") == 0)
            e = escena_agregar(s, resto);
        else if (strcmp(pal, "fin") == 0)
            e = NULL;
        else if (e && strcmp(pal, "modelo") == 0)
            entidad_modelo(e, resto);
        else if (e && strcmp(pal, "prefab") == 0)
            snprintf(e->prefab, MAX_TEXTO, "%s", resto);
        else if (e && strcmp(pal, "pos") == 0)
            sscanf(resto, "%f %f %f", &e->pos[0], &e->pos[1], &e->pos[2]);
        else if (e && strcmp(pal, "rot") == 0)
            sscanf(resto, "%f %f %f", &e->rot[0], &e->rot[1], &e->rot[2]);
        else if (e && strcmp(pal, "esc") == 0)
            sscanf(resto, "%f %f %f", &e->esc[0], &e->esc[1], &e->esc[2]);
        else if (e && strcmp(pal, "comp") == 0) {
            char nom[64];
            int u = 0;
            if (sscanf(resto, "%63s%n", nom, &u) != 1)
                continue;
            const TipoComp *t = comp_buscar(nom);
            if (!t) {                            /* un script que no está: se guarda tal cual */
                int n0 = e->crudo ? (int)strlen(e->crudo) : 0, nl = (int)strlen(l);
                e->crudo = realloc(e->crudo, n0 + nl + 4);
                snprintf(e->crudo + n0, nl + 4, "  %s\n", l);
                continue;
            }
            char *d = entidad_agregar_comp(e, t);
            if (!d)
                continue;
            char *q = resto + u;
            char par[256];
            while (sscanf(q, "%255s%n", par, &u) == 1) {
                q += u;
                char *igual = strchr(par, '=');
                if (igual) {
                    *igual = 0;
                    leer_campo(t, d, par, igual + 1);
                }
            }
        }
    }
    return 0;
}

int escena_guardar(const Escena *s, const char *ruta)
{
    char *t = escena_a_texto(s);
    FILE *f = fopen(ruta, "w");
    if (!f) {
        free(t);
        return -1;
    }
    fputs(t, f);
    fclose(f);
    free(t);
    return 0;
}

int escena_cargar(Escena *s, const char *ruta)
{
    unsigned char *d;
    int n = plat_leer(ruta, &d);
    if (n < 0)
        return -1;
    char *t = malloc(n + 1);
    memcpy(t, d, n);
    t[n] = 0;
    free(d);
    escena_de_texto(s, t);
    free(t);
    return 0;
}
