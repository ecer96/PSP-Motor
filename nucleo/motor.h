/* Lo que usa un script del proyecto (scripts/<Nombre>.c), como un MonoBehaviour de Unity.

   Un script es un componente: sus datos son un struct, sus campos salen en el inspector y se
   guardan en la escena, y el motor llama a sus funciones:
     defecto(d)              valores al agregarlo
     iniciar(e, d, j)        al dar ▶ (o al empezar la escena en la PSP)   — como Start()
     actualizar(e, d, j, dt) cada cuadro jugando; dt en segundos            — como Update()
     dibujar(e, d, j)        si dibuja algo propio (casi nunca hace falta)

   Ejemplo completo (scripts/Saltarin.c):

     #include "motor.h"
     typedef struct { float altura, velocidad; float t; } Saltarin;
     CAMPOS(Saltarin,
         CAMPO(Saltarin, altura, CT_FLOAT, 0, 5),
         CAMPO(Saltarin, velocidad, CT_FLOAT, 0, 20));
     static void defecto(void *d) { Saltarin *s = d; s->altura = 1; s->velocidad = 4; }
     static void actualizar(Entidad *e, void *d, Juego *j, float dt) {
         Saltarin *s = d; (void)j;
         s->t += dt * s->velocidad;
         e->pos[1] = fabsf(sinf(s->t)) * s->altura;
     }
     SCRIPT(Saltarin, "Brinca en su lugar", defecto, NULL, actualizar, NULL)

   Lo más útil:
     e->pos, e->rot (grados), e->esc            la entidad del script
     j->pad.sx, j->pad.sy                       el stick (-1..1)
     j->pad.botones & B_CRUZ                    botón apretado; j->nuevos: recién apretado
     escena_buscar(j->escena, "Cubo")           otra entidad por nombre
     entidad_comp(e, "Forma")                   los datos de otro componente
     entidad_animar(e, "Correr", 1, 0, dt)      animación del modelo (bucle, reiniciar)
     juego_libre(j, e, x, z, radio)             ¿se puede estar ahí? (choques)
     juego_piso(j, x, z, tope, &piso)           la altura del suelo en ese punto
     snprintf(j->cambiar_a, MAX_TEXTO, "otra")  pasar a otra escena
     recursos_modelo("piedra")                  un modelo de assets por su nombre (no hace falta que esté en la escena)
     modelo_dibujar_parte(m, "tapa", &mundo)    dibuja solo una malla de ese modelo (en dibujar)
     motor_log("van %d", n)                     escribe en la Consola del editor
*/
#ifndef MOTOR_H
#define MOTOR_H

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "juego.h"

#define CAMPO(T, campo, tipo, min, max) {#campo, tipo, (int)offsetof(T, campo), min, max, NULL}
#define CAMPO_LISTA(T, campo, opciones) {#campo, CT_INT, (int)offsetof(T, campo), 0, 0, opciones}
#define CAMPOS(T, ...) static const Campo T##_campos[] = {__VA_ARGS__}
#define SIN_CAMPOS(T) static const Campo T##_campos[] = {{NULL, CT_INT, 0, 0, 0, NULL}}

#define SCRIPT(T, ayuda, defecto, iniciar, actualizar, dibujar)                                    \
    const TipoComp SCRIPT_##T = {#T, ayuda, sizeof(T), T##_campos,                                \
                                 T##_campos[0].nombre ? (int)(sizeof(T##_campos) / sizeof(Campo)) \
                                                      : 0,                                         \
                                 defecto, iniciar, actualizar, dibujar};

/* Escribe en la Consola del editor (en la PSP no hace nada). */
void motor_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
