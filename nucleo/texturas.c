#include <stdlib.h>
#include <string.h>
#include "ganchos.h"
#include "texturas.h"

typedef struct {
    RTex *t;
    unsigned long long huella;
    int ancho, alto, fmt, usos;
    int clase;                                   /* 0 = no se tiñe */
    unsigned char *paleta;                       /* sus colores de origen */
} Compartida;

static Compartida *tabla;
static int cuantas, cupo;

/* FNV-1a de 64 bits por palabras (los datos siempre son múltiplos de 4) */
static unsigned long long huella_de(const unsigned char *d, int bytes)
{
    unsigned long long h = 14695981039346656037ULL;
    for (int i = 0; i + 3 < bytes; i += 4) {
        unsigned int v = d[i] | d[i + 1] << 8 | d[i + 2] << 16 | (unsigned int)d[i + 3] << 24;
        h = (h ^ v) * 1099511628211ULL;
    }
    return h;
}

RTex *textura_tomar(int w, int h, int fmt, const unsigned char *datos, int bytes, int *nueva)
{
    unsigned long long hu = huella_de(datos, bytes);
    *nueva = 0;
    for (int i = 0; i < cuantas; i++) {
        Compartida *c = &tabla[i];
        if (c->huella == hu && c->ancho == w && c->alto == h && c->fmt == fmt) {
            c->usos++;
            return c->t;
        }
    }
    *nueva = 1;
    RTex *t = rend_textura_crear(w, h, fmt, datos);
    if (cuantas == cupo) {
        Compartida *mas = realloc(tabla, (cupo + 64) * sizeof(Compartida));
        if (!mas)
            return t;                            /* sin lugar en la tabla: solo no se comparte */
        tabla = mas;
        cupo += 64;
    }
    tabla[cuantas++] = (Compartida){t, hu, w, h, fmt, 1, 0, NULL};
    return t;
}

static void tenir(const Compartida *c)
{
    unsigned char p[1024];
    textura_tenir(c->clase, c->paleta, p);
    rend_textura_paleta(c->t, p);
}

void textura_clase(RTex *t, int clase, const unsigned char *paleta)
{
    for (int i = 0; i < cuantas && clase; i++)
        if (tabla[i].t == t && tabla[i].fmt == 5 && !tabla[i].paleta && (tabla[i].paleta = malloc(1024))) {
            memcpy(tabla[i].paleta, paleta, 1024);
            tabla[i].clase = clase;
            tenir(&tabla[i]);
            return;
        }
}

void texturas_repintar(void)
{
    for (int i = 0; i < cuantas; i++)
        if (tabla[i].paleta)
            tenir(&tabla[i]);
}

void textura_soltar(RTex *t)
{
    for (int i = 0; i < cuantas; i++)
        if (tabla[i].t == t) {
            if (--tabla[i].usos > 0)
                return;
            free(tabla[i].paleta);
            tabla[i] = tabla[--cuantas];
            break;
        }
    rend_textura_borrar(t);
}
