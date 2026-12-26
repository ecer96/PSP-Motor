/* Agua quieta de los lagos: las mismas dos capas del río, sin corriente. La malla es la del modelo
   (material «agua»), que ya trae en cada punto lo hondo que es; el mar es la misma clase de malla y
   se reconoce por su color. */
#ifndef LAGO_H
#define LAGO_H

#include "luz.h"
#include "modelo.h"

int lago_es(const MallaMod *s);
void lago_dibujar(MallaMod *s, const Mat4 *mundo, float t);

#endif
