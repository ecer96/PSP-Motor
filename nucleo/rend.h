/* Capa de dibujo del motor. La misma en la PSP (rend_gu.c, sceGu) y en la PC (rend_gl.c,
   OpenGL fijo): así lo que se ve en el editor es lo que sale en la PSP.
   Los colores de vértice van a la mitad (×2 al dibujar, como GU_FRAGMENT_2X de la PSP). */
#ifndef REND_H
#define REND_H

#include "mat.h"

#define PANTALLA_ANCHO 480
#define PANTALLA_ALTO 272

/* Mismo orden que pide la GU: textura, color, posición. */
typedef struct {
    float u, v;
    unsigned int color;
    float x, y, z;
} Vert;

typedef struct RTex RTex;

#define R_MULT_DE 12.0f
#define R_MULT_A 40.0f

/* modos de rend_triangulos (se combinan) */
enum {
    R_MEZCLA = 1,            /* transparencia por alfa */
    R_AMBAS_CARAS = 2,
    R_CARAS_ATRAS = 4,       /* solo las de atrás (contorno de malla inflada) */
    R_SIN_ESCRIBIR_Z = 8,
    R_RECORTE_ALFA = 16,     /* descarta píxeles casi transparentes */
    R_SIN_NIEBLA = 32,
    R_LINEAS = 64,
    R_FANTASMA = 1024,       /* todo parejo con rend_fantasma de opacidad (con R_MEZCLA): lo que tapa a quien sigue la cámara */
    R_SUMAR = 512,           /* suma su luz a lo ya pintado (brillos); usar con R_SIN_NIEBLA */
    R_REPETIR = 256,         /* la textura se repite fuera de 0..1 (si no, se estira la orilla) */
    R_MULTIPLICAR = 128,     /* multiplica lo ya pintado (gris medio = no cambia); la textura se repite y
                                el efecto se apaga de R_MULT_DE a R_MULT_A metros (de lejos haría ruido) */
};

/* fmt 0 = 5650 (sin alfa), 3 = 8888: rgba = ancho × alto × 4 bytes.
   fmt 5 = 8 bits con paleta: 256 colores RGBA (1024 bytes) y luego ancho × alto índices. */
RTex *rend_textura_crear(int ancho, int alto, int fmt, const unsigned char *rgba);
void rend_textura_paleta(RTex *t, const unsigned char *rgba);     /* fmt 5: otros 256 colores */
void rend_textura_borrar(RTex *t);
void rend_textura(const RTex *t);            /* NULL = blanco */

void rend_camara(const Mat4 *vista, const Mat4 *proyeccion);
void rend_modelo(const Mat4 *m);
void rend_niebla(float inicio, float fin, unsigned int color);

/* Corre la textura de lo que se dibuje después (en vueltas de textura); (0, 0) = quieta. */
void rend_mover_textura(float u, float v);

/* Memoria que vale hasta el final del cuadro (vértices armados por la CPU). */
void *rend_temp(int bytes);
/* Termina de llenar una memoria de rend_temp antes de dibujarla (caché en la PSP). */
void rend_listo(void *p, int bytes);
/* idx = NULL: vértices seguidos. */
void rend_triangulos(const Vert *v, int nv, const unsigned short *idx, int ni, int modo);
void rend_tira(const Vert *v, int nv, int modo);    /* triangle strip */

/* 2D en píxeles de pantalla (letreros, medidor). */
void rend_rect(int x0, int y0, int x1, int y1, unsigned int color);
/* Pedazos de una textura en pantalla: dónde (x, y, w, h) y qué parte (u, v, tw, th, en píxeles). */
typedef struct { short x, y, w, h, u, v, tw, th; unsigned int color; } Img2D;
void rend_imagenes(const RTex *t, const Img2D *img, int n);
/* Triángulos en pantalla (x, y y también u, v en píxeles), con memoria de rend_temp; los colores van enteros. */
void rend_triangulos2d(const RTex *t, Vert *v, int n);
void rend_textura_medidas(const RTex *t, int *ancho, int *alto);

/* Entre rend_sombras(1) y (0), lo que se dibuje solo oscurece, y cada píxel una sola vez aunque se encimen piezas. */
void rend_sombras(int prender);
extern float rend_sombra_fuerza;                 /* 0 a 1 */
extern float rend_fantasma;                      /* 0 a 1, para R_FANTASMA */

/* Cuántos triángulos se dibujaron en el cuadro (para el medidor). */
int rend_tris_cuadro(void);

unsigned int rgba(float r, float g, float b, float a);

#endif
