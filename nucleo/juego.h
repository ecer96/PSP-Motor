/* El bucle: corre los componentes y dibuja la escena. Lo usan la PSP y el ▶ del editor.
   Son símbolos débiles: un proyecto puede poner los suyos en juego/. */
#ifndef JUEGO_H
#define JUEGO_H

#include "escena.h"

enum {
    B_CRUZ = 1, B_CIRCULO = 2, B_CUADRADO = 4, B_TRIANGULO = 8,
    B_L = 16, B_R = 32, B_START = 64, B_SELECT = 128,
    B_ARRIBA = 256, B_ABAJO = 512, B_IZQ = 1024, B_DER = 2048,
};

/* Mando: stick de -1 a 1 (arriba = sy negativo, como el de la PSP) y botones B_*. */
typedef struct {
    float sx, sy;
    unsigned int botones;
} Pad;

struct Juego {
    Escena *escena;
    Pad pad;
    unsigned int nuevos;         /* botones que se apretaron en este cuadro */
    float t;
    int jugando;
    float cam_ojo[3], cam_meta[3], cam_fov;
    float cam_giro;              /* hacia dónde mira la cámara de juego (para el stick) */
    char cambiar_a[MAX_TEXTO];   /* alguien pidió pasar a otra escena */
    char paso[MAX_TEXTO];        /* por dónde se llega a ella ("" = da igual) */
};

void juego_iniciar(Juego *j, Escena *s);        /* llama a iniciar de cada componente */
void juego_actualizar(Juego *j, const Pad *pad, float dt);
/* Después de abrir la escena que se pidió en cambiar_a: acomoda lo que haga falta. desde: la escena de antes. */
void juego_llegar(Juego *j, const char *desde, const char *paso);
/* Dónde se ve un punto del mundo, en píxeles de la PSP, con la cámara del último dibujo. 0 = queda atrás. */
int juego_en_pantalla(const float p[3], float *x, float *y);
/* aspecto = ancho/alto de la vista. editor = 1: también dibuja ayudas de los componentes. */
void juego_dibujar(Juego *j, float aspecto);

/* ¿Se puede estar en (x, z) con radio r? Choca con las Colision y con el límite del Suelo. */
int juego_libre(Juego *j, const Entidad *yo, float x, float z, float r);

/* El suelo en un punto: entidades con Suelo (y modelo con relieve), con Piso (escaleras) y agua. */
typedef struct {
    float y;                     /* altura */
    float plana;                 /* 1 = plano, 0 = pared */
    int escalera;                /* es un Piso, no el terreno */
    float agua;                  /* nivel del agua ahí (-1e9 si no hay) */
} Piso;

#define PISO_ESCALON 0.55f       /* lo más alto que se sube de un paso (m) */

/* tope: de los Piso solo cuenta lo que esté más abajo (para pasar por debajo). 0 si no hay suelo. */
int juego_piso(Juego *j, float x, float z, float tope, Piso *p);
int juego_suelo(Juego *j, float x, float z, Piso *p);       /* solo el terreno, sin escaleras ni plataformas */
/* ¿Puede yo dar el paso a (x, z)? Deja en *y la altura de allá. No sube paredes ni entra a lo hondo. */
int juego_pisable(Juego *j, const Entidad *yo, float x, float z, float *y);

#endif
