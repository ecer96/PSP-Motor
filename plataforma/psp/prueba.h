#ifndef PRUEBA_PSP_H
#define PRUEBA_PSP_H
#include "../../nucleo/juego.h"

int prueba_activa(void);
void prueba_etapa(const char *etapa);
/* Devuelve 0 cuando la prueba terminó (el juego sale). */
int prueba_cuadro(Pad *p, Juego *j, Escena *e);

#endif
