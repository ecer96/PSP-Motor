/* rend.h con la GU de la PSP. */
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspkernel.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "../../nucleo/medidor.h"
#include "../../nucleo/plat.h"
#include "../../nucleo/rend.h"
#include "rend_psp.h"

#define ANCHO_BUFFER 512
#define VERT_FMT (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D)

struct RTex { int ancho, alto, fmt; void *px, *paleta; };

static unsigned int __attribute__((aligned(16))) lista[2][262144];
static int lista_act;
static unsigned int __attribute__((aligned(16))) px_blanco[8 * 8];
static int tris;

unsigned int rgba(float r, float g, float b, float a)
{
    float c[4] = {r, g, b, a};
    unsigned int out = 0;
    for (int i = 0; i < 4; i++) {
        float v = c[i] < 0 ? 0 : (c[i] > 1 ? 1 : c[i]);
        out |= ((unsigned int)(v * 255.0f + 0.5f)) << (i * 8);
    }
    return out;
}

/* Reordena en bloques de 16 bytes × 8 filas (lo que la GE lee más rápido). */
static void swizzle(unsigned char *dst, const unsigned char *src, int ancho_bytes, int alto)
{
    int bloques_x = ancho_bytes / 16;
    for (int by = 0; by < alto / 8; by++)
        for (int bx = 0; bx < bloques_x; bx++)
            for (int f = 0; f < 8; f++) {
                memcpy(dst, src + (by * 8 + f) * ancho_bytes + bx * 16, 16);
                dst += 16;
            }
}

RTex *rend_textura_crear(int w, int h, int fmt, const unsigned char *rgba8)
{
    RTex *t = calloc(1, sizeof(RTex));
    t->ancho = w;
    t->alto = h;
    if (fmt == 5) {                                /* 8 bits con paleta: ya viene listo, solo se reordena */
        t->fmt = GU_PSM_T8;
        t->paleta = memalign(16, 1024);
        memcpy(t->paleta, rgba8, 1024);
        t->px = memalign(16, w * h);
        swizzle(t->px, rgba8 + 1024, w, h);
        sceKernelDcacheWritebackRange(t->paleta, 1024);
        sceKernelDcacheWritebackRange(t->px, w * h);
        return t;
    }
    t->fmt = fmt == 3 ? GU_PSM_8888 : GU_PSM_5650;
    int bpp = fmt == 3 ? 4 : 2, n = w * h;
    unsigned char *lineal = memalign(16, n * bpp);
    if (fmt == 3) {
        memcpy(lineal, rgba8, n * 4);
    } else {
        unsigned short *d = (unsigned short *)lineal;
        for (int i = 0; i < n; i++) {
            const unsigned char *p = rgba8 + i * 4;
            d[i] = (p[0] >> 3) | ((p[1] >> 2) << 5) | ((p[2] >> 3) << 11);
        }
    }
    t->px = memalign(16, n * bpp);
    swizzle(t->px, lineal, w * bpp, h);
    free(lineal);
    sceKernelDcacheWritebackRange(t->px, n * bpp);
    return t;
}

void rend_textura_paleta(RTex *t, const unsigned char *rgba8)
{
    if (!t->paleta)
        return;
    memcpy(t->paleta, rgba8, 1024);
    sceKernelDcacheWritebackRange(t->paleta, 1024);
}

void rend_textura_borrar(RTex *t)
{
    if (!t)
        return;
    free(t->px);
    free(t->paleta);
    free(t);
}

void rend_textura(const RTex *t)
{
    if (t) {
        if (t->paleta) {
            sceGuClutMode(GU_PSM_8888, 0, 0xff, 0);
            sceGuClutLoad(256 / 8, t->paleta);
        }
        sceGuTexMode(t->fmt, 0, 0, 1);
        sceGuTexImage(0, t->ancho, t->alto, t->ancho, t->px);
    } else {
        sceGuTexMode(GU_PSM_8888, 0, 0, 0);
        sceGuTexImage(0, 8, 8, 8, px_blanco);
    }
}

void rend_camara(const Mat4 *v, const Mat4 *p)
{
    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadMatrix((const ScePspFMatrix4 *)p->m);
    sceGumMatrixMode(GU_VIEW);
    sceGumLoadMatrix((const ScePspFMatrix4 *)v->m);
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
}

void rend_modelo(const Mat4 *m)
{
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadMatrix((const ScePspFMatrix4 *)m->m);
}

static float niebla_de, niebla_a;
static unsigned int niebla_color;

void rend_niebla(float inicio, float fin, unsigned int color)
{
    niebla_de = inicio;
    niebla_a = fin;
    niebla_color = color;
    sceGuFog(inicio, fin, color);
    sceGuEnable(GU_FOG);
}

void *rend_temp(int bytes) { return sceGuGetMemory((bytes + 15) & ~15); }
void rend_listo(void *p, int bytes) { sceKernelDcacheWritebackRange(p, (bytes + 63) & ~63); }

static void modo_gu(int modo)
{
    if (modo & (R_MEZCLA | R_SUMAR)) sceGuEnable(GU_BLEND); else sceGuDisable(GU_BLEND);
    if (modo & R_AMBAS_CARAS) {
        sceGuDisable(GU_CULL_FACE);
    } else {
        sceGuEnable(GU_CULL_FACE);
        sceGuFrontFace((modo & R_CARAS_ATRAS) ? GU_CW : GU_CCW);
    }
    sceGuDepthMask((modo & R_SIN_ESCRIBIR_Z) ? GU_TRUE : GU_FALSE);   /* en la GU, TRUE = no escribe */
    if (modo & (R_RECORTE_ALFA | R_MEZCLA)) {
        sceGuAlphaFunc(GU_GREATER, (modo & R_RECORTE_ALFA) ? 0x40 : 0x00, 0xff);
        sceGuEnable(GU_ALPHA_TEST);
    } else {
        sceGuDisable(GU_ALPHA_TEST);
    }
    if (modo & R_SIN_NIEBLA) sceGuDisable(GU_FOG); else sceGuEnable(GU_FOG);
}

void rend_mover_textura(float u, float v) { sceGuTexOffset(u, v); }

/* prende o apaga lo propio de R_MULTIPLICAR: mezcla, repetir la textura y niebla gris que lo desvanece */
static void multiplicar(int prender)
{
    if (prender) {
        sceGuEnable(GU_BLEND);
        sceGuBlendFunc(GU_ADD, GU_DST_COLOR, GU_SRC_COLOR, 0, 0);          /* 2 × textura × lo pintado */
        sceGuFog(R_MULT_DE, R_MULT_A, 0xff808080);
    } else {
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
        sceGuFog(niebla_de, niebla_a, niebla_color);
    }
}

void rend_triangulos(const Vert *v, int nv, const unsigned short *idx, int ni, int modo)
{
    modo_gu(modo);
    if (modo & (R_MULTIPLICAR | R_REPETIR))
        sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    if (modo & R_MULTIPLICAR)
        multiplicar(1);
    if (modo & R_SUMAR)
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xffffff);
    if (modo & R_FANTASMA) {
        const float a = rend_fantasma, b = 1 - a;
        sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, rgba(a, a, a, 0), rgba(b, b, b, 0));
    }
    int prim = (modo & R_LINEAS) ? GU_LINES : GU_TRIANGLES;
    if (idx)
        sceGumDrawArray(prim, VERT_FMT | GU_INDEX_16BIT, ni, idx, v);
    else
        sceGumDrawArray(prim, VERT_FMT, nv, 0, v);
    if (modo & (R_SUMAR | R_FANTASMA))
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    if (modo & R_MULTIPLICAR)
        multiplicar(0);
    if (modo & (R_MULTIPLICAR | R_REPETIR))
        sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    tris += (idx ? ni : nv) / 3;
}

float rend_sombra_fuerza = 0.38f, rend_fantasma = 1;
void rend_sombras(int prender)
{
    if (!prender) {
        sceGuDisable(GU_STENCIL_TEST);
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
        return;
    }
    float k = 1 - rend_sombra_fuerza;
    sceGuEnable(GU_STENCIL_TEST);                /* la marca va en el alfa de la pantalla */
    sceGuStencilFunc(GU_EQUAL, 0, 0xff);
    sceGuStencilOp(GU_KEEP, GU_KEEP, GU_INCR);
    sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0, rgba(k, k, k + (1 - k) * 0.25f, 0));
}

void rend_tira(const Vert *v, int nv, int modo)
{
    modo_gu(modo);
    sceGumDrawArray(GU_TRIANGLE_STRIP, VERT_FMT, nv, 0, v);
    tris += nv - 2;
}

typedef struct { unsigned int color; short x, y, z, relleno; } Vert2D;

void rend_rect(int x0, int y0, int x1, int y1, unsigned int c)
{
    /* color entero y sin duplicar: sin textura la GU no aplica GU_FRAGMENT_2X y salía a media luz */
    unsigned int m = c;
    sceGuDisable(GU_FRAGMENT_2X);
    Vert2D *v = sceGuGetMemory(2 * sizeof(Vert2D));
    v[0] = (Vert2D){m, (short)x0, (short)y0, 0, 0};
    v[1] = (Vert2D){m, (short)x1, (short)y1, 0, 0};
    sceKernelDcacheWritebackRange(v, 64);           /* que la GPU lea lo que escribió la CPU */
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_FOG);
    sceGuEnable(GU_BLEND);
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    sceGuEnable(GU_FRAGMENT_2X);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuEnable(GU_DEPTH_TEST);
}

typedef struct { short u, v; unsigned int color; short x, y, z, relleno; } VertImg;

void rend_imagenes(const RTex *t, const Img2D *g, int n)
{
    int bytes = n * 2 * (int)sizeof(VertImg);
    VertImg *v = rend_temp(bytes);
    for (int i = 0; i < n; i++, g++) {
        unsigned int m = ((g->color & 0xfefefe) >> 1) | (g->color & 0xff000000);
        v[i * 2] = (VertImg){g->u, g->v, m, g->x, g->y, 0, 0};
        v[i * 2 + 1] = (VertImg){(short)(g->u + g->tw), (short)(g->v + g->th), m, (short)(g->x + g->w), (short)(g->y + g->h), 0, 0};
    }
    rend_listo(v, bytes);
    rend_textura(t);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_FOG);
    sceGuEnable(GU_BLEND);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n * 2, 0, v);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_DEPTH_TEST);
}

void rend_textura_medidas(const RTex *t, int *w, int *h) { *w = t->ancho; *h = t->alto; }

void rend_triangulos2d(const RTex *t, Vert *v, int n)
{
    for (int i = 0; i < n; i++)
        v[i].color = ((v[i].color & 0xfefefe) >> 1) | (v[i].color & 0xff000000);
    rend_listo(v, n * (int)sizeof(Vert));
    rend_textura(t);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_FOG);
    sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_BLEND);
    sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, n, 0, v);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_DEPTH_TEST);
    tris += n / 3;
}

int rend_tris_cuadro(void) { return tris; }

void rend_psp_iniciar(void)
{
    for (int i = 0; i < 64; i++)
        px_blanco[i] = 0xffffffff;
    sceKernelDcacheWritebackAll();
    void *fb0 = guGetStaticVramBuffer(ANCHO_BUFFER, PANTALLA_ALTO, GU_PSM_8888);
    void *fb1 = guGetStaticVramBuffer(ANCHO_BUFFER, PANTALLA_ALTO, GU_PSM_8888);
    void *zb = guGetStaticVramBuffer(ANCHO_BUFFER, PANTALLA_ALTO, GU_PSM_4444);
    sceGuInit();
    sceGuStart(GU_DIRECT, lista[0]);
    sceGuDrawBuffer(GU_PSM_8888, fb0, ANCHO_BUFFER);
    sceGuDispBuffer(PANTALLA_ANCHO, PANTALLA_ALTO, fb1, ANCHO_BUFFER);
    sceGuDepthBuffer(zb, ANCHO_BUFFER);
    sceGuOffset(2048 - PANTALLA_ANCHO / 2, 2048 - PANTALLA_ALTO / 2);
    sceGuViewport(2048, 2048, PANTALLA_ANCHO, PANTALLA_ALTO);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, PANTALLA_ANCHO, PANTALLA_ALTO);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuFrontFace(GU_CCW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuEnable(GU_FRAGMENT_2X);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void rend_psp_empezar(const float cielo[3])
{
    lista_act ^= 1;
    tris = 0;
    sceGuStart(GU_DIRECT, lista[lista_act]);
    sceGuClearColor(rgba(cielo[0], cielo[1], cielo[2], 1));
    sceGuClearDepth(0);
    sceGuClearStencil(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
}

int rend_psp_lista_max;                             /* bytes de la lista de dibujo más llena */

void rend_psp_terminar(void)
{
    int usada = sceGuCheckList();
    if (usada > rend_psp_lista_max)
        rend_psp_lista_max = usada;
    static double antes;
    double a = plat_segundos();
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    double b = plat_segundos();
    medida.cpu += ((float)(a - antes) * 1000 - medida.cpu) * 0.1f;      /* lo que tarda el procesador, sin esperar a la pantalla */
    medida.gpu += ((float)(b - a) * 1000 - medida.gpu) * 0.1f;          /* y lo que todavía le falta a la gráfica */
    sceDisplayWaitVblankStart();
    antes = plat_segundos();
    sceGuSwapBuffers();
}
