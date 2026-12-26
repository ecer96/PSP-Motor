/* Adornos pintados con el pincel (pasto, flores, piedras): muchos a la vez y casi sin costo.
   No son entidades: van en una lista por escena (<escena>.matas) y se dibujan juntos, por cuadros
   de 6 m. Son decoración: no se mueven, y se atraviesan. */
#ifndef MATAS_H
#define MATAS_H

#include "juego.h"

#define MATAS_CLASES 16

typedef struct { short x, z, giro, esc; } Mata;      /* centímetros, grados y por ciento */

typedef struct {
    char modelo[MAX_TEXTO], malla[32];               /* malla "" = el modelo entero */
    Mata *m;
    int n, cap;
} ClaseMata;

typedef struct { ClaseMata c[MATAS_CLASES]; int n; float lejos; } Matas;
extern Matas matas;                                  /* las de la escena abierta */

/* Lo dibujado en el último cuadro, y la memoria que ocupan todas. */
typedef struct { int plantas, tris, ordenes, bytes; } MedidaMatas;
extern MedidaMatas matas_medida;
extern int matas_modo;                               /* para medir: 1 normal, 0 sin dibujar, 2 una por una */

void matas_vaciar(void);
int matas_abrir(const char *ruta_escena);            /* cuántas trae (0 si no hay archivo) */
int matas_guardar(const char *ruta_escena);          /* -1 si no se pudo; sin adornos, quita el archivo */
char *matas_a_texto(int con_vacias);                 /* memoria de malloc */
int matas_de_texto(const char *texto);

int matas_clase(const char *modelo, const char *malla);          /* la busca o la agrega; -1 si no caben más */
void matas_quitar_clase(int k);
int matas_poner(int k, Mata m);                      /* 0 si no hubo memoria */
int matas_tris(int k);                               /* triángulos de una sola */
/* Cambió el suelo o la lista en ese rectángulo del mundo: esos cuadros se arman otra vez. */
void matas_rehacer_en(float ax, float az, float bx, float bz);
void matas_rehacer(void);
/* Cuántos triángulos de adornos dibujaría el juego con esa cámara (sin dibujar; cuenta lo ya armado). */
int matas_contar(const float ojo[3], const Mat4 *vista, const Mat4 *proy, float niebla_fin);
void matas_dibujar(Juego *j, const Mat4 *vista, const Mat4 *proy, float niebla_fin);

#endif
