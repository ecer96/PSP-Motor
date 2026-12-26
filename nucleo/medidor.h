#ifndef MEDIDOR_H
#define MEDIDOR_H

typedef struct {
    float fps, ms, ms_peor, cpu, gpu;       /* cpu, gpu: ms de trabajo por cuadro (PSP) */
    int tris, ram_usada, ram_libre, vram, modelos;
    int en_camara, con_modelo;              /* entidades con modelo: dibujadas y totales */
} Medida;

extern Medida medida;

void medidor_cuadro(float dt);              /* llamar una vez por cuadro (tras dibujar) */
void medidor_dibujar(int x, int y);         /* panel chico en píxeles de pantalla */

#endif
