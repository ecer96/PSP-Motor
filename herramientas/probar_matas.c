/* Prueba de los adornos sin ventana visible: archivo, alturas, cuadros y ahorro.
   Se compila con nucleo/*.c nucleo/comps/*.c plataforma/pc/*.c, SDL2 y OpenGL. Uso: probar_matas <proyecto> <escena> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "../nucleo/matas.h"
#include "../nucleo/medidor.h"
#include "../nucleo/plat.h"
#include "../nucleo/ganchos.h"

void motor_log(const char *f, ...) { (void)f; }
static int fallas;
static void ver(const char *que, int bien, double v) { printf("%s  %-52s %.4f\n", bien ? "bien " : "FALLA", que, v); fallas += !bien; }

int main(int c, char **v)
{
    if (c < 3) return 1;
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window *w = SDL_CreateWindow("", 0, 0, 480, 272, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!w || !SDL_GL_CreateContext(w)) { puts("sin OpenGL"); return 1; }
    Escena s;
    Juego j;
    char ruta[400];
    memset(&j, 0, sizeof(j));
    recursos_carpeta(v[1]);
    escena_iniciar(&s);
    snprintf(ruta, sizeof(ruta), "%s/escenas/%s.escena", v[1], v[2]);
    if (escena_cargar(&s, ruta) < 0) return 1;
    proyecto_escena(v[2], 1);
    juego_iniciar(&j, &s);
    j.jugando = 1;
    Pad p = {0, 0, 0};
    for (int i = 0; i < 60; i++) juego_actualizar(&j, &p, 1 / 60.0f);
    matas_vaciar();
    int a = matas_clase("adorno_a", "e1"), b = matas_clase("adorno_b", "e1");
    ver("la misma clase no se repite", matas_clase("adorno_a", "e1") == a, a);
    srand(3);
    for (int i = 0; i < 1000; i++)
        matas_poner(i % 3 ? a : b, (Mata){(short)(rand() % 5000 - 2500), (short)(rand() % 4600 - 2300), (short)(rand() % 360), (short)(80 + rand() % 40)});
    char *t = matas_a_texto(1);
    int n = matas_de_texto(t);
    char *u = matas_a_texto(1);
    ver("se guarda y se lee igual", n == 1000 && !strcmp(t, u), n);
    free(u);
    int sin = 0, van = 0;
    for (int modo = 0; modo < 3; modo++) {
        matas_modo = modo;
        double t0 = 0;
        for (int i = 0; i < 60; i++) {
            if (i == 10) t0 = plat_segundos();
            van = rend_tris_cuadro();                /* aquí nadie lo pone en cero */
            juego_dibujar(&j, 480 / 272.0f);
            van = rend_tris_cuadro() - van;
        }
        if (!modo) sin = van;
        printf("       modo %d: %.3f ms por cuadro en la PC, %d tris, %d plantas, %d órdenes, %d KB\n", modo, (plat_segundos() - t0) / 50 * 1000,
               van, matas_medida.plantas, matas_medida.ordenes, matas_medida.bytes / 1024);
        if (modo == 1) {
            ver("dibuja y la cuenta de triángulos cuadra", matas_medida.tris > 0 && van - sin == matas_medida.tris, van - sin);
            ver("pocas órdenes para muchas plantas", matas_medida.ordenes * 4 < matas_medida.plantas, matas_medida.ordenes);
        }
    }
    matas_modo = 1;
    int antes = matas_medida.bytes;
    juego_dibujar(&j, 480 / 272.0f);
    matas_rehacer_en(-5, -5, 5, 5);
    juego_dibujar(&j, 480 / 272.0f);
    juego_dibujar(&j, 480 / 272.0f);
    ver("rehacer un pedazo no pierde ni duplica memoria", matas_medida.bytes == antes, matas_medida.bytes - antes);
    j.jugando = 0;
    juego_dibujar(&j, 480 / 272.0f);
    ver("editando no se adelgaza lo lejano", matas_medida.plantas > 0, matas_medida.plantas);
    matas_vaciar();
    juego_dibujar(&j, 480 / 272.0f);
    ver("al vaciar no queda memoria", matas_medida.bytes == 0, matas_medida.bytes);
    matas_de_texto("basura\n1 2 3");
    ver("un archivo dañado no rompe", matas.n == 0, matas.n);
    free(t);
    printf("%d fallas\n", fallas);
    return fallas;
}
