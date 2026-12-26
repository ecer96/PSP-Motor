/* Pruebas sin manos en la PSP: las pone cada proyecto en juego/psp/; aquí van vacías. */
#include "prueba.h"

#define VACIO __attribute__((weak))
VACIO int prueba_activa(void) { return 0; }
VACIO void prueba_etapa(const char *etapa) { (void)etapa; }
VACIO int prueba_cuadro(Pad *p, Juego *j, Escena *e) { (void)p; (void)j; (void)e; return 1; }
