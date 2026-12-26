/* El ambiente de una escena: luces de punto (comps/luces.c), sol, sombras y cielo (comps/cielo.c). */
#ifndef AMBIENTE_H
#define AMBIENTE_H

#include "juego.h"

#define MAX_LUCES 12

typedef struct {
    float p[3], color[3], alcance, fuerza;       /* fuerza ya con el titileo de este cuadro */
} LuzViva;

extern LuzViva luces[MAX_LUCES];                 /* las prendidas cerca de lo que mira la cámara */
extern int nluces;

typedef struct { float x[3], y[3], f[3]; } Camara3;   /* derecha, arriba y hacia el ojo */
Camara3 ambiente_camara(const Juego *j);
/* Cuadro de cara a la cámara (6 vértices): centro, medio ancho, medio alto y pedazo de textura. */
int ambiente_cuadro_cam(Vert *v, const float c[3], const float x[3], const float y[3], float w, float h,
                        float u0, float v0, float u1, float v1, unsigned int color);
const RTex *ambiente_textura(const char *modelo, const char *malla);
float ambiente_azar(float a, float b);           /* 0 a 1, siempre el mismo para el mismo lugar */

void ambiente_juntar(Juego *j);                  /* antes de dibujar: qué luces hay cerca */
void ambiente_personaje(const float p[3]);       /* la luz que le llega a lo que se dibuje después (NULL = ninguna) */
void ambiente_hacia(const float p[3], float d[3]);    /* hacia qué luz queda, más largo = más luz */
void sol_poner(Juego *j);                        /* antes de dibujar: dirección y color de la luz */
float sol_sombra(void);
typedef struct { float y, n[3]; } PisoSombra;
int sombra_piso(Juego *j, const float p[3], PisoSombra *s);
void sombra_en(const float p[3], const PisoSombra *s);
void sombra_personaje(Juego *j, const float p[3]);
void cielo_dibujar(Juego *j);                    /* lo primero de todo */
void ambiente_encima(Juego *j);                  /* después de los modelos: charcos de luz y ambiente_extra */

#endif
