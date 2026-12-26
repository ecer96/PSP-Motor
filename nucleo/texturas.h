/* Texturas compartidas: si dos modelos traen la misma imagen (piezas de un mismo objeto),
   se guarda una sola vez en memoria. */
#ifndef TEXTURAS_H
#define TEXTURAS_H

#include "rend.h"

/* bytes: tamaño de datos. *nueva = 1 si hubo que crearla, 0 si ya estaba. */
RTex *textura_tomar(int ancho, int alto, int fmt, const unsigned char *datos, int bytes, int *nueva);
/* El grupo de textura_grupo (ganchos.h): guarda sus colores de origen y la tiñe. */
void textura_clase(RTex *t, int clase, const unsigned char *paleta);
void texturas_repintar(void);                    /* cambió el tinte: a todas */
void textura_soltar(RTex *t);

#endif
