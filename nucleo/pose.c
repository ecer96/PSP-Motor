/* Qué animación lleva una entidad y su mezcla corta al cambiar. */
#include <stdlib.h>
#include <string.h>
#include "escena.h"
#include "modelo.h"

#define MEZCLA_SEG 0.15f

void pose_iniciar(Pose *p)
{
    memset(p, 0, sizeof(*p));
    p->act = p->prev = -1;
    p->mezcla = 1.0f;
    p->parpadeo = 2.5f;
    p->bucle_act = p->bucle_prev = 1;
}

void pose_animar(Pose *p, const Modelo *m, int anim, int bucle, int reiniciar, float dt)
{
    (void)m;
    if (anim != p->act || reiniciar) {
        p->prev = p->act;
        p->t_prev = p->t_act;
        p->bucle_prev = p->bucle_act;
        p->act = anim;
        p->bucle_act = bucle;
        p->t_act = 0.0f;
        p->mezcla = p->prev < 0 ? 1.0f : 0.0f;
    }
    p->t_act += dt;
    p->t_prev += dt;
    p->mezcla += (dt < 0 ? -dt : dt) / MEZCLA_SEG;      /* también cuando va de regreso */
    if (p->mezcla > 1.0f)
        p->mezcla = 1.0f;
    p->parpadeo -= dt;
    if (p->parpadeo < -0.12f)
        p->parpadeo = 2.5f + (rand() % 300) / 100.0f;
}

int modelo_anim(const Modelo *m, const char *nombre)
{
    for (int a = 0; a < m->nanims; a++)
        if (strcmp(m->anim[a].nombre, nombre) == 0)
            return a;
    return -1;
}

float modelo_duracion(const Modelo *m, int a)
{
    if (a < 0 || a >= m->nanims)
        return 0.0f;
    return (m->anim[a].cuadros - 1) / m->anim[a].fps;
}

int modelo_hueso(const Modelo *m, const char *nombre)
{
    for (int i = 0; i < m->nhuesos; i++)
        if (strcmp(m->hueso[i], nombre) == 0)
            return i;
    return -1;
}

int entidad_hueso(Entidad *e, const char *hueso, float p[3])
{
    int h = e->mod ? modelo_hueso(e->mod, hueso) : -1;
    if (h < 0)
        return 0;
    const float *r = e->mod->reposo + h * 12;
    float quieto[3] = {r[3], r[7], r[11]};       /* su lugar en reposo, llevado a la pose */
    Mat4 m = entidad_matriz(e);
    modelo_punto(e->mod, &e->pose, &m, h, quieto, p);
    return 1;
}

int entidad_hueso_mat(Entidad *e, const char *hueso, Mat4 *w)
{
    int h = e->mod ? modelo_hueso(e->mod, hueso) : -1;
    if (h < 0)
        return 0;
    static const float EJE[4][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}};
    Mat4 m = entidad_matriz(e);
    float p[4][3];
    for (int i = 0; i < 4; i++)
        modelo_punto(e->mod, &e->pose, &m, h, EJE[i], p[i]);
    *w = m4_identidad();
    for (int c = 0; c < 4; c++)
        for (int f = 0; f < 3; f++)
            w->m[c * 4 + f] = c < 3 ? p[c][f] - p[3][f] : p[3][f];
    return 1;
}
