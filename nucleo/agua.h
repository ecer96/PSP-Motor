/* Agua de los ríos: una cinta que sigue la curva del cauce, con dos capas de textura que corren a
   distinto paso (fondo turquesa y, encima, vetas de luz). La calcula el editor al trazar el río y va
   en <escena>.agua. Marca el nivel del agua: lo hondo no se puede cruzar, igual que en los lagos. */
#ifndef AGUA_H
#define AGUA_H

#include "juego.h"

#define AGUA_PUNTOS 7                                /* a lo ancho */
extern const float agua_lado[AGUA_PUNTOS];           /* de -1 (una orilla) a 1 (la otra) */

/* Un corte del río: centro y nivel, de ahí a la orilla, y lo hondo en cada punto. Centímetros. */
typedef struct { short x, z, y, dx, dz, hondo[AGUA_PUNTOS]; } CorteAgua;

void agua_vaciar(void);
int agua_rio(float corriente);                       /* empieza otro río (m por segundo); 0 si no cupo */
int agua_corte(CorteAgua c);                         /* le agrega un corte, río abajo */
int agua_abrir(const char *ruta_escena);             /* cuántos ríos trae */
int agua_guardar(const char *ruta_escena);           /* -1 si no se pudo; sin ríos, quita el archivo */
char *agua_a_texto(void);                            /* memoria de malloc */
int agua_de_texto(const char *texto);

int agua_nivel(float x, float z, float *y);          /* 0 si ahí no hay río */
void agua_dibujar(Juego *j, const Mat4 *vista, const Mat4 *proy, float niebla_fin);
extern int agua_modo;                                /* para medir: 0 = sin dibujar */
float agua_azar(int x, int y, int s);                 /* de 0 a 1 */
float agua_ruido(float u, float v, int px, int py, int s);     /* se repite cada px × py casillas */
RTex *agua_capa(int k);                              /* 0 = fondo, 1 = vetas de luz */

/* entre agua.c y agua_ver.c */
typedef struct { CorteAgua *c; int n, cap; float corriente; } Rio;
typedef struct {
    int rio, de, n;                                  /* cortes de..de+n-1 */
    float min[3], max[3], hecha[8];
    Vert *v[2];                                      /* una por capa; NULL = sin armar */
} TrozoAgua;
extern Rio *agua_rios;
extern TrozoAgua *agua_trozos;
extern int agua_nrios, agua_ntrozos;
void agua_trozar(void);                              /* los parte si cambiaron */
void agua_punto(const CorteAgua *c, int k, float p[3]);

#endif
