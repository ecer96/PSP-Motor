/* Solo en la PC: empezar y terminar el dibujo en un rectángulo de la ventana (la vista
   «Escena» del editor o toda la ventana). */
#ifndef REND_PC_H
#define REND_PC_H

void rend_pc_empezar(int x, int y, int ancho, int alto, const float cielo[3]);
void rend_pc_terminar(void);

/* Cambia un rectángulo de una textura ya cargada (editor de terrenos). */
void rend_pc_textura_parte(RTex *t, int x, int y, int w, int h, const unsigned char *rgba);

#endif
