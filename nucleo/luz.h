/* La luz que reciben los modelos: el sol, el tono de la escena y la luz de punto más cercana. */
#ifndef LUZ_H
#define LUZ_H

#include "mat.h"

typedef struct { float sol[3], punto[3], brillo; } LuzMalla;     /* direcciones en el espacio de los vértices */

LuzMalla luz_malla(const Mat4 *mundo, float destello);
void luz_vertice(const LuzMalla *l, int flags, const float n[3], float t[3]);    /* color de banda de un vértice */
void luz_tono(int flags, float l, float p, float t[3]);   /* lo mismo, con los ángulos ya sacados */
/* Lo que cambió desde la última vez que se armó esa pieza (guarda: 8 valores). */
int luz_cambio(const LuzMalla *l, float guarda[8], int apuntar);
int luz_dia_cambio(const float guarda[8]);       /* se nubló o se despejó: lo armado se rehace una vez y se queda */
int luz_tono_cambio(const LuzMalla *l, const float guarda[8]);     /* solo el color de la escena, no hacia dónde queda el sol */

#endif
