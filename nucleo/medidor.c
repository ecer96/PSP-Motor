/* Medidor de desarrollo: FPS, ms por cuadro, RAM, VRAM y triángulos. Se prende y apaga
   (L + SELECT en la PSP). Es una herramienta, no parte del juego: no sale con medidor apagado. */
#include <stdio.h>
#include <string.h>
#include "medidor.h"
#include "plat.h"
#include "rend.h"
#include "escena.h"

static float acum, ms_max, fps, ms;
static int cuadros;
Medida medida;

void medidor_cuadro(float dt)
{
    acum += dt;
    cuadros++;
    if (dt * 1000.0f > ms_max)
        ms_max = dt * 1000.0f;
    if (acum >= 0.5f) {
        fps = cuadros / acum;
        ms = acum * 1000.0f / cuadros;
        medida.fps = fps;
        medida.ms = ms;
        medida.ms_peor = ms_max;
        acum = 0;
        cuadros = 0;
        ms_max = 0;
    }
    medida.tris = rend_tris_cuadro();
    medida.ram_usada = plat_ram_usada();
    medida.ram_libre = plat_ram_libre();
    medida.vram = plat_vram_usada();
    medida.modelos = recursos_bytes();
}

/* fuente de 3×5: una fila por byte (3 bits) */
static const char LETRAS[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ./%:-";
static const unsigned char GLIFO[][5] = {
    {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 3, 1, 7}, {5, 5, 7, 1, 1},
    {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7},
    {2, 5, 7, 5, 5}, {6, 5, 6, 5, 6}, {3, 4, 4, 4, 3}, {6, 5, 5, 5, 6}, {7, 4, 6, 4, 7},
    {7, 4, 6, 4, 4}, {3, 4, 5, 5, 3}, {5, 5, 7, 5, 5}, {7, 2, 2, 2, 7}, {1, 1, 1, 5, 2},
    {5, 5, 6, 5, 5}, {4, 4, 4, 4, 7}, {5, 7, 7, 5, 5}, {6, 5, 5, 5, 5}, {2, 5, 5, 5, 2},
    {6, 5, 6, 4, 4}, {2, 5, 5, 6, 3}, {6, 5, 6, 5, 5}, {3, 4, 2, 1, 6}, {7, 2, 2, 2, 2},
    {5, 5, 5, 5, 7}, {5, 5, 5, 5, 2}, {5, 5, 7, 7, 5}, {5, 5, 2, 5, 5}, {5, 5, 2, 2, 2},
    {7, 1, 2, 4, 7}, {0, 0, 0, 0, 2}, {1, 1, 2, 4, 4}, {5, 1, 2, 4, 5}, {0, 2, 0, 2, 0},
    {0, 0, 7, 0, 0},
};

#define MAX_TRAZOS 700
static Img2D trazo[MAX_TRAZOS];
static int ntrazos;

/* Junta los puntos seguidos de cada renglón; medidor_dibujar pinta todo de una vez. */
static void texto(int x, int y, const char *s, unsigned int c)
{
    for (; *s; s++, x += 4) {
        const char *k = strchr(LETRAS, *s >= 'a' && *s <= 'z' ? *s - 32 : *s);
        for (int f = 0; k && f < 5; f++)
            for (int b = 0, g = GLIFO[k - LETRAS][f], n; b < 3; b += n + 1) {
                for (n = 0; b + n < 3 && g & (4 >> (b + n)); n++)
                    ;
                if (n && ntrazos < MAX_TRAZOS)
                    trazo[ntrazos++] = (Img2D){(short)(x + b), (short)(y + f), (short)n, 1, 0, 0, 8, 8, c};
            }
    }
}

void medidor_dibujar(int x, int y)
{
    char l[4][48];
    snprintf(l[0], 48, "FPS %.0f  CPU %.1f GPU %.1f", medida.fps, medida.cpu, medida.gpu);
    snprintf(l[1], 48, "RAM %.1f/%.1fMB", medida.ram_usada / 1048576.0f,
             (medida.ram_usada + medida.ram_libre) / 1048576.0f);
    snprintf(l[2], 48, "VRAM %.2f/2MB", medida.vram / 1048576.0f);
    snprintf(l[3], 48, "TRIS %d", medida.tris);
    rend_rect(x - 3, y - 3, x + 110, y + 4 * 9 + 1, rgba(0, 0, 0, 0.55f));
    unsigned int verde = rgba(0.5f, 1, 0.5f, 1), rojo = rgba(1, 0.4f, 0.3f, 1);
    texto(x, y, l[0], medida.fps < 55 ? rojo : verde);
    texto(x, y + 9, l[1], medida.ram_libre < 2 * 1048576 ? rojo : verde);
    texto(x, y + 18, l[2], verde);
    texto(x, y + 27, l[3], medida.tris > 12000 ? rojo : verde);
    static RTex *blanca;
    if (!blanca) {
        unsigned char px[8 * 8 * 4];
        memset(px, 255, sizeof(px));
        blanca = rend_textura_crear(8, 8, 3, px);
    }
    rend_imagenes(blanca, trazo, ntrazos);
    ntrazos = 0;
}
