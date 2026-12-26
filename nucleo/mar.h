/* El mar: a diferencia de ríos y lagos, su superficie sube y baja con olas y lleva espuma en la orilla.
   La malla es la del modelo de agua de la escena (material «agua»), con el azul del mar en sus puntos. */
#ifndef MAR_H
#define MAR_H

#include "juego.h"
#include "modelo.h"

int mar_es(const MallaMod *s);
void mar_escena(Juego *j);                           /* antes de dibujar: de ahí sale el fondo y la cámara */
void mar_juntar(MallaMod *s, const Mat4 *mundo, float t);
void mar_pintar(void);                               /* pinta lo juntado, capa por capa: cambia menos de textura */
float mar_ola(float x, float z);                      /* cuánto sube la ola ahí, en mar abierto (m) */
void mar_liberar(struct Mar *m);

#endif
