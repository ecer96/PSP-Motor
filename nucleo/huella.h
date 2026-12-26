/* Huella: por dónde estorba un modelo visto desde arriba (sus paredes a la altura del cuerpo). */
#ifndef HUELLA_H
#define HUELLA_H

#include "modelo.h"

#define HUELLA_PASO 0.25f        /* tamaño del cuadrito, en metros del mundo */
#define HUELLA_DE 0.6f           /* franja que estorba, en metros desde la base: lo más bajo se sube */
#define HUELLA_PISABLE 0.65f     /* lo mismo si además se pisa (comp Piso): deja subir a su borde */
#define HUELLA_A 1.6f

typedef struct Huella {
    float x0, z0, paso;          /* en el espacio del modelo */
    int nx, nz;
    unsigned char *lleno;        /* nx × nz */
} Huella;

/* escala: la de la entidad (la huella se hace una vez por modelo). NULL si a esa altura no hay nada. */
const Huella *huella_de(Modelo *m, float escala, float desde);
void huella_liberar(Huella *h);
/* ¿Un círculo de radio r en (x, z) toca la huella? Todo en el espacio del modelo. */
int huella_toca(const Huella *h, float x, float z, float r);

#endif
