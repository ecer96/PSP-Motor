/* Las versiones que no hacen nada de ganchos.h. */
#include <string.h>
#include "ganchos.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"
#define VACIO __attribute__((weak))

VACIO const TipoComp *const *juego_componentes(int *n) { *n = 0; return NULL; }

VACIO const float *dia_luz(void) { static const float uno[3] = {1, 1, 1}; return uno; }
VACIO float dia_nublado(void) { return 0; }
VACIO void dia_cielo(const float cielo[3], float out[3]) { memcpy(out, cielo, 3 * sizeof(float)); }

VACIO int textura_grupo(const char *modelo) { return 0; }
VACIO void textura_tenir(int grupo, const unsigned char *de, unsigned char *a) { memcpy(a, de, 1024); }

VACIO int piso_extra(Entidad *e, float x, float z, float *y) { return 0; }
VACIO int piso_sin_limite(Juego *j) { return 0; }

VACIO void ambiente_extra(Juego *j) {}

VACIO void proyecto_escena(const char *escena, int primera) {}
VACIO void proyecto_archivo(const char *ruta) {}
VACIO int proyecto_continuar(char escena[MAX_TEXTO]) { return 0; }
VACIO void proyecto_colocar(Juego *j) {}
VACIO void proyecto_desde_cero(void) {}
