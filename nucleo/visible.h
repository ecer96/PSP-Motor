/* Recorte por cámara: qué modelos vale la pena mandar a la GPU. */
#ifndef VISIBLE_H
#define VISIBLE_H

#include "mat.h"

/* 0 si la caja (en el espacio del modelo) queda entera fuera de la cámara o detrás del final
   de la niebla (ahí todo es del color del cielo). vista_modelo = vista · mundo. */
int caja_visible(const Mat4 *vista_modelo, const Mat4 *proy, const float min[3], const float max[3],
                 float holgura, float niebla_fin);

#endif
