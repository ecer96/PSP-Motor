/* rend.h con OpenGL fijo (2.1), imitando a la GU de la PSP: color de vértice ×2, texturas
   reducidas a 5650 como en la PSP, niebla lineal y las mismas caras. */
#include <GL/gl.h>
#include <stdlib.h>
#include <string.h>
#include "../../nucleo/rend.h"
#include "rend_pc.h"

struct RTex { GLuint id; int ancho, alto, fmt; unsigned char *indices; };      /* indices: fmt 5, para cambiarle los colores */

static GLuint blanca;
static Mat4 vista, proy;
static unsigned char *arena;
static int arena_cap, arena_usada, tris;
static int vx, vy, vw, vh;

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

static void preparar(void)
{
    static int listo;
    if (listo)
        return;
    listo = 1;
    unsigned int px = 0xffffffff;
    glGenTextures(1, &blanca);
    glBindTexture(GL_TEXTURE_2D, blanca);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

RTex *rend_textura_crear(int w, int h, int fmt, const unsigned char *rgba8)
{
    preparar();
    RTex *t = calloc(1, sizeof(RTex));
    t->ancho = w;
    t->alto = h;
    t->fmt = fmt;
    unsigned char *px = malloc(w * h * 4);
    if (fmt == 5)                                 /* índices de 8 bits → color de su paleta */
        for (int i = 0; i < w * h; i++)
            memcpy(px + i * 4, rgba8 + rgba8[1024 + i] * 4, 4);
    else
        memcpy(px, rgba8, w * h * 4);
    if (fmt == 0)                                 /* lo que pierde la PSP en 5650 */
        for (int i = 0; i < w * h; i++) {
            px[i * 4] &= 0xf8;
            px[i * 4 + 1] &= 0xfc;
            px[i * 4 + 2] &= 0xf8;
            px[i * 4 + 3] = 255;
        }
    glGenTextures(1, &t->id);
    glBindTexture(GL_TEXTURE_2D, t->id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    free(px);
    if (fmt == 5 && (t->indices = malloc(w * h)))
        memcpy(t->indices, rgba8 + 1024, w * h);
    return t;
}

void rend_textura_paleta(RTex *t, const unsigned char *rgba8)
{
    const int n = t->ancho * t->alto;
    unsigned char *px = t->indices ? malloc(n * 4) : NULL;
    if (!px)
        return;
    for (int i = 0; i < n; i++)
        memcpy(px + i * 4, rgba8 + t->indices[i] * 4, 4);
    rend_pc_textura_parte(t, 0, 0, t->ancho, t->alto, px);
    free(px);
}

void rend_pc_textura_parte(RTex *t, int x, int y, int w, int h, const unsigned char *px)
{
    glBindTexture(GL_TEXTURE_2D, t->id);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
}

void rend_textura_borrar(RTex *t)
{
    if (!t)
        return;
    glDeleteTextures(1, &t->id);
    free(t->indices);
    free(t);
}

void rend_textura(const RTex *t)
{
    preparar();
    glBindTexture(GL_TEXTURE_2D, t ? t->id : blanca);
}

void rend_camara(const Mat4 *v, const Mat4 *p)
{
    vista = *v;
    proy = *p;
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proy.m);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(vista.m);
}

void rend_modelo(const Mat4 *m)
{
    Mat4 mv = m4_mul(vista, *m);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(mv.m);
}

static float niebla_de, niebla_a, niebla_color[4];

void rend_niebla(float inicio, float fin, unsigned int color)
{
    float c[4] = {(color & 0xff) / 255.0f, ((color >> 8) & 0xff) / 255.0f,
                  ((color >> 16) & 0xff) / 255.0f, 1};
    niebla_de = inicio;
    niebla_a = fin;
    memcpy(niebla_color, c, sizeof(c));
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, inicio);
    glFogf(GL_FOG_END, fin);
    glFogfv(GL_FOG_COLOR, c);
    glEnable(GL_FOG);
}

/* Memoria del cuadro: bloques que se sueltan al empezar el siguiente. */
static unsigned char *viejos[64];
static int nviejos;

void *rend_temp(int bytes)
{
    bytes = (bytes + 15) & ~15;
    if (arena_usada + bytes > arena_cap) {
        if (arena && nviejos < 64)
            viejos[nviejos++] = arena;
        arena_cap = bytes * 2 > (4 << 20) ? bytes * 2 : (4 << 20);
        arena = malloc(arena_cap);
        arena_usada = 0;
    }
    void *p = arena + arena_usada;
    arena_usada += bytes;
    return p;
}

void rend_listo(void *p, int bytes) { (void)p; (void)bytes; }

static void modo_gl(int modo)
{
    if (modo & (R_MEZCLA | R_SUMAR)) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, (modo & R_SUMAR) ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
    if (modo & R_AMBAS_CARAS) {
        glDisable(GL_CULL_FACE);
    } else {
        glEnable(GL_CULL_FACE);
        glCullFace((modo & R_CARAS_ATRAS) ? GL_FRONT : GL_BACK);
    }
    glDepthMask((modo & R_SIN_ESCRIBIR_Z) ? GL_FALSE : GL_TRUE);
    if (modo & (R_RECORTE_ALFA | R_MEZCLA)) {
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, (modo & R_RECORTE_ALFA) ? 0.25f : 0.0f);
    } else {
        glDisable(GL_ALPHA_TEST);
    }
    if (modo & R_SIN_NIEBLA)
        glDisable(GL_FOG);
    else
        glEnable(GL_FOG);
}

static void repetir(int prender)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, prender ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, prender ? GL_REPEAT : GL_CLAMP_TO_EDGE);
}

void rend_mover_textura(float u, float v)
{
    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();
    glTranslatef(u, v, 0);
    glMatrixMode(GL_MODELVIEW);
}

/* prende o apaga lo propio de R_MULTIPLICAR: mezcla, repetir la textura y niebla gris que lo desvanece */
static void multiplicar(int prender)
{
    static const float gris[4] = {0.5f, 0.5f, 0.5f, 1};
    if (prender) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
        glDepthFunc(GL_LEQUAL);
    }
    glFogf(GL_FOG_START, prender ? R_MULT_DE : niebla_de);
    glFogf(GL_FOG_END, prender ? R_MULT_A : niebla_a);
    glFogfv(GL_FOG_COLOR, prender ? gris : niebla_color);
}

static int sombra;
static void punteros(const Vert *v)
{
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vert), &v->x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vert), &v->color);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vert), &v->u);
}

void rend_triangulos(const Vert *v, int nv, const unsigned short *idx, int ni, int modo)
{
    modo_gl(modo);
    if (modo & (R_MULTIPLICAR | R_REPETIR))
        repetir(1);
    if (modo & R_MULTIPLICAR)
        multiplicar(1);
    if (modo & R_FANTASMA) {
        glBlendColor(0, 0, 0, rend_fantasma);
        glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
    }
    punteros(v);
    if (sombra) {
        glDisableClientState(GL_COLOR_ARRAY);
        glColor4f(0, 0, 0.03f, rend_sombra_fuerza);
    }
    GLenum prim = (modo & R_LINEAS) ? GL_LINES : GL_TRIANGLES;
    if (idx)
        glDrawElements(prim, ni, GL_UNSIGNED_SHORT, idx);
    else
        glDrawArrays(prim, 0, nv);
    if (modo & R_MULTIPLICAR)
        multiplicar(0);
    if (modo & (R_MULTIPLICAR | R_REPETIR))
        repetir(0);
    tris += (idx ? ni : nv) / 3;
}

float rend_sombra_fuerza = 0.38f, rend_fantasma = 1;
void rend_sombras(int prender)
{
    sombra = prender;
    if (prender) {
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_EQUAL, 0, 0xff);
        glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
    } else {
        glDisable(GL_STENCIL_TEST);
    }
}

void rend_tira(const Vert *v, int nv, int modo)
{
    modo_gl(modo);
    punteros(v);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, nv);
    tris += nv - 2;
}

static void plano(int entrar)
{
    glMatrixMode(GL_PROJECTION);
    if (!entrar) {
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glTexEnvi(GL_TEXTURE_ENV, GL_RGB_SCALE, 2);
        glEnable(GL_DEPTH_TEST);
        return;
    }
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, PANTALLA_ANCHO, PANTALLA_ALTO, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexEnvi(GL_TEXTURE_ENV, GL_RGB_SCALE, 1);  /* los colores 2D van enteros (sin la mitad del ×2) */
}

static void color_2d(unsigned int c) { glColor4ub(c & 0xff, (c >> 8) & 0xff, (c >> 16) & 0xff, c >> 24); }

void rend_rect(int x0, int y0, int x1, int y1, unsigned int color)
{
    plano(1);
    rend_textura(NULL);
    color_2d(color);
    glBegin(GL_QUADS);
    glVertex2i(x0, y0); glVertex2i(x1, y0); glVertex2i(x1, y1); glVertex2i(x0, y1);
    glEnd();
    plano(0);
}

void rend_imagenes(const RTex *t, const Img2D *g, int n)
{
    plano(1);
    rend_textura(t);
    glBegin(GL_QUADS);
    for (int i = 0; i < n; i++, g++) {
        float u0 = (float)g->u / t->ancho, v0 = (float)g->v / t->alto;
        float u1 = (float)(g->u + g->tw) / t->ancho, v1 = (float)(g->v + g->th) / t->alto;
        color_2d(g->color);
        glTexCoord2f(u0, v0); glVertex2i(g->x, g->y);
        glTexCoord2f(u1, v0); glVertex2i(g->x + g->w, g->y);
        glTexCoord2f(u1, v1); glVertex2i(g->x + g->w, g->y + g->h);
        glTexCoord2f(u0, v1); glVertex2i(g->x, g->y + g->h);
    }
    glEnd();
    plano(0);
}

void rend_textura_medidas(const RTex *t, int *w, int *h) { *w = t->ancho; *h = t->alto; }

void rend_triangulos2d(const RTex *t, Vert *v, int n)
{
    plano(1);
    rend_textura(t);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < n; i++, v++) {
        color_2d(v->color);
        if (t)
            glTexCoord2f(v->u / t->ancho, v->v / t->alto);
        glVertex2f(v->x, v->y);
    }
    glEnd();
    plano(0);
    tris += n / 3;
}

int rend_tris_cuadro(void) { return tris; }

void rend_pc_empezar(int x, int y, int w, int h, const float cielo[3])
{
    preparar();
    vx = x; vy = y; vw = w; vh = h;
    for (int i = 0; i < nviejos; i++)
        free(viejos[i]);
    nviejos = 0;
    arena_usada = 0;
    tris = 0;
    glViewport(x, y, w, h);
    glScissor(x, y, w, h);
    glEnable(GL_SCISSOR_TEST);
    glClearColor(cielo[0], cielo[1], cielo[2], 1);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glFrontFace(GL_CCW);
    glEnable(GL_TEXTURE_2D);
    glShadeModel(GL_SMOOTH);
    /* color = textura × vértice × 2, alfa = textura × vértice (GU_FRAGMENT_2X) */
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_RGB_SCALE, 2);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, GL_PRIMARY_COLOR);
}

void rend_pc_terminar(void)
{
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_RGB_SCALE, 1);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}
