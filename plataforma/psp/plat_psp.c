/* plat.h en la PSP. */
#include <pspkernel.h>
#include <malloc.h>
#include <stdio.h>
#include "../../nucleo/plat.h"

#define RAM_JUEGO (24 * 1024 * 1024)
#define CODIGO (1536 * 1024)              /* EBOOT, pila y listas de dibujo (aprox.) */

int plat_leer(const char *ruta, unsigned char **datos)
{
    FILE *f = fopen(ruta, "rb");
    if (!f)
        return -1;
    fseek(f, 0, SEEK_END);
    int n = (int)ftell(f);
    fseek(f, 0, SEEK_SET);
    *datos = plat_alinear(n + 1);
    if (!*datos || fread(*datos, 1, n, f) != (size_t)n) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return n;
}

void *plat_alinear(int bytes) { return memalign(16, (bytes + 15) & ~15); }
void plat_cache(void *p, int bytes) { sceKernelDcacheWritebackRange(p, (bytes + 63) & ~63); }
double plat_segundos(void) { return sceKernelGetSystemTimeWide() / 1000000.0; }

int plat_ram_usada(void)
{
    struct mallinfo mi = mallinfo();
    return mi.uordblks + CODIGO;
}

int plat_ram_libre(void) { return RAM_JUEGO - plat_ram_usada(); }
int plat_vram_usada(void) { return 512 * 272 * 4 * 2 + 512 * 272 * 2; }
