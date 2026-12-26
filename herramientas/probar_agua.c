/* Prueba del agua de los ríos sin ventana visible: archivo, nivel, trozos y una foto con la cámara del juego.
   Se compila igual que probar_matas.c. Uso: probar_agua <foto.ppm> [segundos] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include <SDL_opengl.h>
#include "../nucleo/agua.h"
#include "../nucleo/plat.h"
#include "../plataforma/pc/rend_pc.h"

void motor_log(const char *f, ...) { (void)f; }
static int fallas;
static void ver(const char *que, int bien, double v) { printf("%s  %-46s %.4f\n", bien ? "bien " : "FALLA", que, v); fallas += !bien; }

int main(int c, char **v)
{
    if (c < 2) return 1;
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window *w = SDL_CreateWindow("", 0, 0, 960, 544, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!w || !SDL_GL_CreateContext(w)) { puts("sin OpenGL"); return 1; }
    agua_rio(1);
    for (int i = 0; i <= 40; i++) {                  /* un río de 8 m que serpentea y baja 1 m */
        const float x = -30 + i * 1.5f, z = 4 * sinf(x * 0.12f), d = 0.48f * cosf(x * 0.12f), l = sqrtf(1 + d * d);
        CorteAgua k = {(short)(x * 100), (short)(z * 100), (short)(100 - i * 2.5f), (short)(-d / l * 400), (short)(400 / l), {0, 60, 115, 120, 115, 60, 0}};
        agua_corte(k);
    }
    float y = 0;
    ver("hay agua en medio", agua_nivel(0, 0, &y), y);
    ver("a la altura que toca (0.5 m)", fabsf(y - 0.5f) < 0.03f, y);
    ver("no hay agua fuera de la orilla", !agua_nivel(0, 6, &y), 0);
    ver("40 tramos en trozos de 8", agua_ntrozos == 5, agua_ntrozos);
    int huecos = 0;
    for (int i = 0; i < 580; i++) { float x = -29 + i * 0.1f; huecos += !agua_nivel(x, 4 * sinf(x * 0.12f), &y); }
    ver("sin huecos a lo largo", huecos == 0, huecos);
    char *t = agua_a_texto();
    ver("se lee un río", agua_de_texto(t) == 1, agua_nrios);
    char *u = agua_a_texto();
    ver("se guarda y se lee igual", !strcmp(t, u), strlen(t));
    Juego j;
    memset(&j, 0, sizeof(j));
    j.jugando = 1;
    j.t = c > 2 ? strtof(v[2], NULL) : 3;
    const float inc = 48 * 3.14159f / 180, meta[3] = {0, 0.8f, 1}, ojo[3] = {0, 0.8f + 10 * sinf(inc), 1 + 10 * cosf(inc)};
    const Mat4 vista = m4_mirar(ojo, meta), proy = m4_perspectiva(50, 480 / 272.0f, 0.3f, 200);
    rend_pc_empezar(0, 0, 960, 544, (const float[3]){0.72f, 0.60f, 0.40f});       /* arena */
    modelo_luz((const float[3]){1, 1, 1});
    rend_textura(NULL);
    rend_camara(&vista, &proy);
    rend_niebla(35, 80, 0xffffffff);
    double a = plat_segundos();
    agua_dibujar(&j, &vista, &proy, 80);
    glFinish();
    printf("      la primera vez (con los dibujos): %.1f ms\n", (plat_segundos() - a) * 1000);
    unsigned char *px = malloc(960 * 544 * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, 960, 544, GL_RGB, GL_UNSIGNED_BYTE, px);
    FILE *f = fopen(v[1], "wb");
    fprintf(f, "P6\n960 544\n255\n");
    for (int r = 543; r >= 0; r--) fwrite(px + r * 960 * 3, 1, 960 * 3, f);
    fclose(f);
    agua_vaciar();
    ver("vacía no hay agua", !agua_nivel(0, 0, &y) && agua_ntrozos == 0, 0);
    free(t); free(u); free(px);
    printf("%d fallas\n", fallas);
    return fallas != 0;
}
