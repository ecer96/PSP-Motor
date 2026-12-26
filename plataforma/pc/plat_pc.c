/* plat.h en la PC. La RAM que muestra es la que se ocuparía en una PSP. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../../nucleo/plat.h"
#include "../../nucleo/escena.h"

#define RAM_PSP (24 * 1024 * 1024)       /* PSP 1000; la 2000/3000 deja 52 MB */
#define BASE_PSP (3 * 1024 * 1024)       /* EBOOT, pila y listas de dibujo, medido en la PSP */

int plat_leer(const char *ruta, unsigned char **datos)
{
    FILE *f = fopen(ruta, "rb");
    if (!f)
        return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    *datos = plat_alinear((int)n + 1);
    if (fread(*datos, 1, n, f) != (size_t)n) {
        fclose(f);
        free(*datos);
        return -1;
    }
    fclose(f);
    return (int)n;
}

void *plat_alinear(int bytes) { return aligned_alloc(16, (bytes + 15) & ~15); }
void plat_cache(void *p, int bytes) { (void)p; (void)bytes; }

double plat_segundos(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int plat_ram_usada(void) { return BASE_PSP + recursos_bytes(); }
int plat_ram_libre(void) { return RAM_PSP - plat_ram_usada(); }
/* 2 pantallas 512×272×4 y profundidad 512×272×2, como en la PSP */
int plat_vram_usada(void) { return 512 * 272 * 4 * 2 + 512 * 272 * 2; }
