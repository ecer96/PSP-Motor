/* Lo poco que cambia entre la PSP y la PC fuera del dibujo. */
#ifndef PLAT_H
#define PLAT_H

/* Lee un archivo entero en memoria alineada a 16 (liberar con free). -1 si falla. */
int plat_leer(const char *ruta, unsigned char **datos);
void *plat_alinear(int bytes);
/* Deja escrita la memoria para la GPU (PSP); en la PC no hace nada. */
void plat_cache(void *p, int bytes);
double plat_segundos(void);
/* RAM del juego: usada por el motor y libre (en la PC, lo que quedaría en una PSP). */
int plat_ram_usada(void);
int plat_ram_libre(void);
int plat_vram_usada(void);

#endif
