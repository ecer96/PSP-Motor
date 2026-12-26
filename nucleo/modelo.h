/* Modelos .mpsp (los hace herramientas/importar.py): mallas que siguen a una paleta de
   huesos, texturas y animaciones como matrices por cuadro. Sirve para personajes con piel,
   piezas rígidas y modelos fijos. */
#ifndef MODELO_H
#define MODELO_H

#include "rend.h"

typedef struct {
    float p[3], n[3], uv[2];
    unsigned char j[4];
    float w[4];
} VertMod;                       /* 52 bytes, igual que en importar.py */

enum { MM_CONTORNO = 1, MM_TRANSPARENTE = 2, MM_LUZ_BLENDER = 4, MM_MULTIPLICAR = 8,
       MM_AGUA = 16,             /* transparente, se dibuja al final y no se pisa: marca el nivel */
       MM_COLOR_VERT = 32,       /* los 4 pesos (que una pieza rígida no usa) son su color */
       MM_MOVER = 64, MM_SIN_LUZ = 128,
       MM_DOBLE = 256,           /* se ve por los dos lados: telas y pelo de una sola capa */
       MM_INVISIBLE = 512 };     /* no se dibuja: solo estorba el paso (paredes de un camino) */

typedef struct {
    char nombre[32];
    int tex, flags, grupo;       /* grupo: 0 siempre, 1 ojos abiertos, 2 ojos cerrados, 4 y más: se esconde con el bit (grupo - 4) de Pose.tapa */
    unsigned int color;
    int fijo;                    /* hueso de la pieza rígida, o -1 si lleva piel */
    int nv, ni;
    int corte;                   /* cuántos índices del principio son la primera parte (modelo_tramo); 0 = no está partida */
    VertMod *v;
    unsigned short *idx;
    /* piezas rígidas: vértices ya armados (se rehacen solo si cambia la luz) */
    Vert *hecho, *borde;
    float min[3], max[3];        /* su caja, sin mover */
    float mover[2];              /* MM_MOVER: vueltas de textura por segundo */
    float hecha[8];              /* con qué luz se armó (luz.c) */
    struct Mar *mar;             /* si es mar: lo hondo, las olas y la espuma (mar.c) */
} MallaMod;

typedef struct {
    char nombre[32];
    int cuadros;
    float fps;
    float *mats;                 /* cuadros × huesos × 12 (3×4 por filas) */
} AnimMod;

typedef struct Modelo {
    char nombre[64];
    int ntex;
    RTex **tex;
    int nhuesos;
    char (*hueso)[32];
    float *reposo;               /* huesos × 12 */
    int nmallas;
    MallaMod *malla;
    float min[3], max[3];
    int nanims;
    AnimMod *anim;
    int agua;                    /* alguna malla es agua */
    int defecto;                 /* anim que se ve sin animar (Quieto/Idle), o -1 */
    int bytes;                   /* memoria que ocupa (medidor) */
    int tris;
    struct Huella *huella;       /* por dónde estorba (huella.c); se hace al primer choque */
    int huella_hecha;
} Modelo;

/* Estado de animación de una entidad. */
typedef struct {
    int act, prev, bucle_act, bucle_prev;
    float t_act, t_prev, mezcla, parpadeo;
    int tapa;                    /* grupos de mallas que no se dibujan, un bit cada uno */
} Pose;

Modelo *modelo_cargar(const char *ruta);
void modelo_liberar(Modelo *m);
void modelo_paleta_soltar(void);                /* la pose guardada ya no vale */
/* 0 = sin contorno en lo que se dibuje después (personajes lejanos: la mitad de trabajo). */
void modelo_contorno(int si);
int modelo_anim(const Modelo *m, const char *nombre);          /* -1 si no está */
float modelo_duracion(const Modelo *m, int anim);
int modelo_hueso(const Modelo *m, const char *nombre);

void pose_iniciar(Pose *p);
/* Pone o sigue una animación (con mezcla corta). reiniciar = empezarla aunque ya esté. */
void pose_animar(Pose *p, const Modelo *m, int anim, int bucle, int reiniciar, float dt);

/* pose = NULL: reposo. destello 0..1: más brillo. */
void modelo_dibujar(Modelo *m, const Pose *pose, const Mat4 *mundo, float destello);
/* Un modelo hecho con los huesos de otro, dibujado con la pose de aquel. Sale cada malla cuyo grupo esté en el bit de
   grupos. Con gira, su último hueso es propio: cuelga de ese hueso y se mueve con gira. */
void modelo_dibujar_sobre(Modelo *m, const Modelo *cuerpo, const Pose *pose, const Mat4 *mundo, int grupos, const char *hueso,
                          const Mat4 *gira, float destello);
/* Solo la malla con ese nombre: un archivo con varias piezas o etapas. 0 = no la tiene.
   Hecho para muchas copias: todas usan la luz de la primera, así no se rehacen aunque estén giradas. */
int modelo_dibujar_parte(Modelo *m, const char *malla, const Mat4 *mundo);
/* Muchas copias del mismo modelo, giradas, con una sola luz (no se rehacen). alfa 0 = lo normal, 1 = opaco,
   menos = se ve a través, -1 = solo su sombra. */
void modelo_copias(float alfa);
void modelo_tramo(int cual);                     /* qué se dibuja de las mallas partidas (corte): 0 = todo, 1 = la primera parte, 2 = el resto */
/* Mientras esté puesto, las piezas rígidas fuera de la cámara no se dibujan (NULL = quitarlo). */
void modelo_recorte(const Mat4 *vista, const Mat4 *proy, float niebla_fin);
/* Luz de la escena: tiñe todo lo que lleva bandas toon (1,1,1 = de día). */
void modelo_luz(const float c[3]);
/* Luz de punto cercana sobre lo que lleva bandas toon: color (0 = ninguna) y hacia dónde queda. */
void modelo_luz_punto(const float c[3], const float hacia[3]);
/* Segundos del juego, para las texturas que se mueven. */
void modelo_tiempo(float t);
/* Altura de la superficie en (x, z), en el espacio del modelo y sin pasar de tope. 0 si no hay. */
int modelo_altura(const Modelo *m, float x, float z, float tope, float *alto, float *inclinada);
/* Punto p (espacio de la malla, en reposo) llevado por el hueso h a la pose y al mundo. */
void modelo_punto(const Modelo *m, const Pose *pose, const Mat4 *mundo, int h, const float p[3],
                  float out[3]);

#endif
