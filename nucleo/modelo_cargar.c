/* Lee y suelta los .mpsp (el formato está en herramientas/importar.py). */
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "ganchos.h"
#include "modelo.h"
#include "plat.h"
#include "mar.h"
#include "texturas.h"
#include "huella.h"

static const unsigned char *cur;

static unsigned int u32(void) { unsigned int v; memcpy(&v, cur, 4); cur += 4; return v; }
static float f32(void) { float v; memcpy(&v, cur, 4); cur += 4; return v; }

static void *bloque(int bytes, int *total)
{
    void *d = plat_alinear(bytes);
    memcpy(d, cur, bytes);
    cur += bytes;
    *total += bytes;
    plat_cache(d, bytes);                        /* la GPU de la PSP lee los índices de la RAM */
    return d;
}

Modelo *modelo_cargar(const char *ruta)
{
    unsigned char *datos;
    if (plat_leer(ruta, &datos) < 0)
        return NULL;
    if (memcmp(datos, "MPS1", 4) != 0) {
        free(datos);
        return NULL;
    }
    Modelo *m = calloc(1, sizeof(Modelo));
    const char *b = strrchr(ruta, '/');
    strncpy(m->nombre, b ? b + 1 : ruta, sizeof(m->nombre) - 1);
    cur = datos + 4;
    m->ntex = u32();
    m->tex = calloc(m->ntex ? m->ntex : 1, sizeof(RTex *));
    for (int i = 0; i < m->ntex; i++) {
        int w = u32(), h = u32(), fmt = u32();
        int bytes = fmt == 5 ? 1024 + w * h : w * h * 4, nueva;
        m->tex[i] = textura_tomar(w, h, fmt, cur, bytes, &nueva);
        textura_clase(m->tex[i], textura_grupo(m->nombre), cur);
        cur += bytes;
        if (nueva)
            m->bytes += fmt == 5 ? 1024 + w * h : w * h * (fmt == 3 ? 4 : 2);
    }
    m->nhuesos = u32();
    m->hueso = calloc(m->nhuesos, 32);
    memcpy(m->hueso, cur, m->nhuesos * 32);
    cur += m->nhuesos * 32;
    m->reposo = bloque(m->nhuesos * 48, &m->bytes);
    m->nmallas = u32();
    m->malla = calloc(m->nmallas, sizeof(MallaMod));
    for (int i = 0; i < m->nmallas; i++) {
        MallaMod *s = &m->malla[i];
        memcpy(s->nombre, cur, 32);
        s->nombre[31] = 0;
        cur += 32;
        s->tex = (int)u32();
        s->flags = u32();
        s->grupo = u32();
        s->color = u32();
        s->fijo = (int)u32();
        s->nv = u32();
        s->ni = u32();
        s->v = bloque(s->nv * (int)sizeof(VertMod), &m->bytes);
        s->idx = bloque(s->ni * 2, &m->bytes);
        if (s->ni & 1)
            cur += 2;
        if (s->flags & MM_MOVER) {
            s->mover[0] = f32();
            s->mover[1] = f32();
        }
        m->agua |= (s->flags & MM_AGUA) != 0;
        for (int e = 0; e < 3; e++) {
            s->min[e] = 1e9f;
            s->max[e] = -1e9f;
            for (int k = 0; k < s->nv; k++) {
                s->min[e] = fminf(s->min[e], s->v[k].p[e]);
                s->max[e] = fmaxf(s->max[e], s->v[k].p[e]);
            }
        }
        m->tris += s->ni / 3;
    }
    for (int i = 0; i < 3; i++) m->min[i] = f32();
    for (int i = 0; i < 3; i++) m->max[i] = f32();
    m->nanims = u32();
    m->anim = calloc(m->nanims ? m->nanims : 1, sizeof(AnimMod));
    for (int a = 0; a < m->nanims; a++) {
        AnimMod *an = &m->anim[a];
        memcpy(an->nombre, cur, 32);
        an->nombre[31] = 0;
        cur += 32;
        an->cuadros = u32();
        an->fps = f32();
        an->mats = bloque(an->cuadros * m->nhuesos * 48, &m->bytes);
    }
    free(datos);
    m->defecto = m->nanims ? 0 : -1;
    const char *quietos[] = {"Quieto", "Idle", "idle", "Reposo"};
    for (int k = (int)(sizeof(quietos) / sizeof(*quietos)) - 1; k >= 0; k--)
        if (modelo_anim(m, quietos[k]) >= 0)
            m->defecto = modelo_anim(m, quietos[k]);
    return m;
}

void modelo_liberar(Modelo *m)
{
    if (!m)
        return;
    modelo_paleta_soltar();
    for (int i = 0; i < m->ntex; i++)
        textura_soltar(m->tex[i]);
    for (int i = 0; i < m->nmallas; i++) {
        free(m->malla[i].v);
        free(m->malla[i].idx);
        free(m->malla[i].hecho);
        free(m->malla[i].borde);
        mar_liberar(m->malla[i].mar);
    }
    for (int a = 0; a < m->nanims; a++)
        free(m->anim[a].mats);
    huella_liberar(m->huella);
    free(m->tex);
    free(m->hueso);
    free(m->reposo);
    free(m->malla);
    free(m->anim);
    free(m);
}
