/* El juego en la PSP: carga la escena de inicio.txt y corre los componentes.
   L + SELECT prende y apaga el medidor (FPS, RAM, VRAM, triángulos). */
#include <pspctrl.h>
#include <pspkernel.h>
#include <stdio.h>
#include <string.h>
#include "../../nucleo/juego.h"
#include "../../nucleo/matas.h"
#include "../../nucleo/agua.h"
#include "../../nucleo/medidor.h"
#include "../../nucleo/ganchos.h"
#include "../../nucleo/plat.h"
#include "prueba.h"
#include "rend_psp.h"

PSP_MODULE_INFO("MotorPSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

static int seguir = 1;

static int al_salir(int a, int b, void *c)
{
    (void)a; (void)b; (void)c;
    seguir = 0;
    return 0;
}

static int hilo_salir(SceSize n, void *a)
{
    (void)n; (void)a;
    int cb = sceKernelCreateCallback("salir", al_salir, NULL);
    sceKernelRegisterExitCallback(cb);
    sceKernelSleepThreadCB();
    return 0;
}

void scripts_registrar(void);                       /* hecho por exportar_psp.sh */

void motor_log(const char *fmt, ...) { (void)fmt; }

static Escena escena;
static FILE *reg;                                  /* registro.txt: arranque y errores */

static void anotar(const char *msg, int n)
{
    if (!reg)
        reg = fopen("registro.txt", "w");
    if (reg) {
        fprintf(reg, "%s %d\n", msg, n);
        fflush(reg);
    }
}
static Juego juego;

static char actual[MAX_TEXTO];                     /* la escena abierta */

static int abrir(const char *nombre)
{
    char ruta[128];
    snprintf(ruta, sizeof(ruta), "escenas/%s.escena", nombre);
    if (escena_cargar(&escena, ruta) < 0) {
        anotar("no pude abrir la escena", 0);
        return -1;
    }
    recursos_limpiar(&escena);
    matas_abrir(ruta);
    agua_abrir(ruta);
    proyecto_escena(nombre, !actual[0]);
    juego_iniciar(&juego, &escena);
    for (int i = 0; i < escena.n; i++)
        if (escena.ent[i].modelo[0] && !escena.ent[i].mod)
            anotar("falta un modelo en la entidad", i);
    juego.jugando = 1;
    snprintf(actual, sizeof(actual), "%s", nombre);
    return 0;
}

static Pad leer_pad(void)
{
    SceCtrlData c;
    sceCtrlPeekBufferPositive(&c, 1);
    Pad p = {(c.Lx - 128) / 127.0f, (c.Ly - 128) / 127.0f, 0};
    struct { unsigned psp, b; } m[] = {
        {PSP_CTRL_CROSS, B_CRUZ}, {PSP_CTRL_CIRCLE, B_CIRCULO}, {PSP_CTRL_SQUARE, B_CUADRADO},
        {PSP_CTRL_TRIANGLE, B_TRIANGULO}, {PSP_CTRL_LTRIGGER, B_L}, {PSP_CTRL_RTRIGGER, B_R},
        {PSP_CTRL_START, B_START}, {PSP_CTRL_SELECT, B_SELECT}, {PSP_CTRL_UP, B_ARRIBA},
        {PSP_CTRL_DOWN, B_ABAJO}, {PSP_CTRL_LEFT, B_IZQ}, {PSP_CTRL_RIGHT, B_DER}};
    for (unsigned i = 0; i < sizeof(m) / sizeof(*m); i++)
        if (c.Buttons & m[i].psp)
            p.botones |= m[i].b;
    return p;
}

int main(void)
{
    int th = sceKernelCreateThread("salir", hilo_salir, 0x11, 0xFA0, 0, 0);
    if (th >= 0)
        sceKernelStartThread(th, 0, 0);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    rend_psp_iniciar();
    recursos_carpeta(".");
    scripts_registrar();
    escena_iniciar(&escena);

    char inicio[MAX_TEXTO] = "inicio";
    unsigned char *d;
    int n = plat_leer("inicio.txt", &d);
    if (n > 0) {
        int k = 0;
        while (k < n && k < MAX_TEXTO - 1 && d[k] > ' ') {
            inicio[k] = d[k];
            k++;
        }
        inicio[k] = 0;
    }
    /* sigue donde se guardó (si el proyecto guarda); con L y R apretados al arrancar, empieza de cero */
    char guardada[MAX_TEXTO];
    SceCtrlData c;
    proyecto_archivo("partida.bin");
    sceCtrlReadBufferPositive(&c, 1);
    if ((c.Buttons & PSP_CTRL_LTRIGGER) && (c.Buttons & PSP_CTRL_RTRIGGER))
        proyecto_desde_cero();
    if (!proyecto_continuar(guardada) || abrir(guardada) < 0)
        abrir(inicio);
    proyecto_colocar(&juego);

    int medidor = 1;
    int prueba = prueba_activa();
    double antes = plat_segundos();
    while (seguir) {
        double ahora = plat_segundos();
        float dt = (float)(ahora - antes);
        antes = ahora;
        if (dt > 0.1f)
            dt = 0.1f;
        Pad p = leer_pad();
        if (prueba && !prueba_cuadro(&p, &juego, &escena))
            break;
        juego_actualizar(&juego, &p, dt);
        if ((juego.nuevos & B_SELECT) && (juego.pad.botones & B_L))     /* L + SELECT */
            medidor = !medidor;
        if (juego.cambiar_a[0]) {
            char destino[MAX_TEXTO], desde[MAX_TEXTO], paso[MAX_TEXTO];
            strcpy(destino, juego.cambiar_a);
            strcpy(desde, actual);
            strcpy(paso, juego.paso);
            if (abrir(destino) == 0)
                juego_llegar(&juego, desde, paso);
        }
        rend_psp_empezar(escena.cielo);
        juego_dibujar(&juego, (float)PANTALLA_ANCHO / PANTALLA_ALTO);
        medidor_cuadro(dt);
        if (medidor)
            medidor_dibujar(6, PANTALLA_ALTO - 42);
        rend_psp_terminar();
    }
    sceKernelExitGame();
    return 0;
}
