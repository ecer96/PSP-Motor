#ifndef TOON_H
#define TOON_H

/* Luz por bandas (toon). */
extern float TOON_SOL[3];                /* hacia el sol; lo mueve el componente Sol */
extern const float TOON_MEDIO_PERSONAJE[3];
extern const float TOON_MEDIO_PROP[3];

/* l = N·L sin recortar; devuelve el color de banda (sombra fría → medio → luz cálida). */
void toon_banda(float l, const float medio[3], float out[3]);

/* Las mismas 3 bandas del material de Blender (que multiplica en lineal), ya pasadas a sRGB:
   para modelos cuya textura se aprobó con esa luz ("luz": "blender" al importar). */
void toon_banda_blender(float l, float out[3]);

#endif
