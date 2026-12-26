/* Sombras: la silueta de lo que se acaba de dibujar, aplastada en el piso en sentido contrario a la luz.
   Usa los vértices ya armados del cuadro: no vuelve a calcular la pose. */
#ifndef SOMBRA_H
#define SOMBRA_H

#include "rend.h"

/* Lo que se dibuje después deja sombra en el plano (punto, normal), con la luz hacia «luz». NULL = ya no. */
void sombra_empezar(const float punto[3], const float normal[3], const float luz[3]);
void sombra_anotar(const Vert *v, int nv, const unsigned short *idx, int ni, const Mat4 *mundo);
void sombras_pintar(void);                       /* después de los modelos opacos; vacía la lista */

#endif
