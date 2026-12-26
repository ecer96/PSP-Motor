/* Lo que un proyecto puede cambiarle al motor desde su carpeta juego/. El motor trae versiones que no hacen nada
   (ganchos_vacios.c, símbolos débiles); una función con el mismo nombre en juego/ las reemplaza. */
#ifndef GANCHOS_H
#define GANCHOS_H

#include "juego.h"

/* Componentes propios compilados con el motor: salen en el editor después de los de fábrica. */
const TipoComp *const *juego_componentes(int *n);

/* La luz del día */
const float *dia_luz(void);                      /* por cuánto se multiplica (rgb) */
float dia_nublado(void);                         /* 0 despejado, 1 cubierto: sin sol y con menos sombra */
void dia_cielo(const float cielo[3], float out[3]);

/* Texturas que cambian de color sin cargarlas otra vez; texturas_repintar() las vuelve a teñir. */
int textura_grupo(const char *modelo);           /* 0 = no se tiñe */
void textura_tenir(int grupo, const unsigned char *de, unsigned char *a);    /* paletas de 256 colores RGBA */

/* El suelo */
int piso_extra(Entidad *e, float x, float z, float *y);     /* esta entidad también se pisa, a esa altura */
int piso_sin_limite(Juego *j);                   /* 1 = se puede bajar cualquier altura */

void ambiente_extra(Juego *j);                   /* efectos transparentes, después de los modelos y las luces */

/* Arranque y guardado, para la PSP y el ▶ del editor */
void proyecto_escena(const char *escena, int primera);      /* se va a abrir; primera = empieza el juego */
void proyecto_archivo(const char *ruta);         /* dónde; NULL = no guardar */
int proyecto_continuar(char escena[MAX_TEXTO]);  /* 1 = hay algo guardado, en esa escena */
void proyecto_colocar(Juego *j);                 /* ya abierta: pone todo como estaba */
void proyecto_desde_cero(void);                  /* aparta lo guardado */

#endif
