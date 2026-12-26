#include <math.h>
#include <string.h>
#include "juego.h"
#include "agua.h"
#include "ambiente.h"
#include "ganchos.h"
#include "huella.h"
#include "mar.h"
#include "matas.h"
#include "medidor.h"
#include "sombra.h"
#include "visible.h"

#define DEBIL __attribute__((weak))
#define SIN_TINTA 18.0f          /* m: más lejos los modelos animados van sin contorno ni sombra (la mitad de trabajo) */

static Mat4 camara;                              /* proyección × vista del último dibujo */

DEBIL void juego_iniciar(Juego *j, Escena *s)
{
    memset(j, 0, sizeof(*j));
    j->escena = s;
    j->cam_fov = 50.0f;
    j->cam_ojo[1] = 8.0f;
    j->cam_ojo[2] = 9.0f;
    for (int i = 0; i < s->n; i++) {
        Entidad *e = &s->ent[i];
        if (e->modelo[0] && !e->mod)
            e->mod = recursos_modelo(e->modelo);
        pose_iniciar(&e->pose);
        for (int k = 0; k < e->ncomp; k++)
            if (e->comp[k].tipo->iniciar)
                e->comp[k].tipo->iniciar(e, e->comp[k].d, j);
    }
}

DEBIL void juego_llegar(Juego *j, const char *desde, const char *paso) { (void)j; (void)desde; (void)paso; }

DEBIL void juego_actualizar(Juego *j, const Pad *pad, float dt)
{
    Escena *s = j->escena;
    j->nuevos = pad->botones & ~j->pad.botones;
    j->pad = *pad;
    j->t += dt;
    for (int i = 0; i < s->n; i++) {
        Entidad *e = &s->ent[i];
        e->anim_puesta = 0;
        for (int k = 0; k < e->ncomp; k++)
            if (e->comp[k].tipo->actualizar)
                e->comp[k].tipo->actualizar(e, e->comp[k].d, j, dt);
        if (e->mod && !e->anim_puesta && e->mod->nanims > 0)
            pose_animar(&e->pose, e->mod, e->pose.act < 0 ? 0 : e->pose.act, 1, 0, dt);
        e->destello = fmaxf(0, e->destello - dt * 4.0f);
    }
}

DEBIL int juego_en_pantalla(const float p[3], float *x, float *y)
{
    const float *m = camara.m, w = m[3] * p[0] + m[7] * p[1] + m[11] * p[2] + m[15];
    if (w <= 0.01f)
        return 0;
    *x = (0.5f + 0.5f * (m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12]) / w) * PANTALLA_ANCHO;
    *y = (0.5f - 0.5f * (m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13]) / w) * PANTALLA_ALTO;
    return 1;
}

/* Un modelo, si la cámara lo alcanza a ver. */
static void dibujar_modelo(Juego *j, Entidad *e, const Mat4 *vista, const Mat4 *proy, float fondo)
{
    const float *mn = e->mod->min, *mx = e->mod->max;
    const Mat4 m = entidad_matriz(e), vm = m4_mul(*vista, m);
    const int animado = e->mod->nanims > 0;
    float holgura = 0.05f;                       /* el contorno infla un poco la malla */
    if (animado)                                 /* la caja es la del reposo: en movimiento se puede salir */
        holgura += fmaxf(mx[0] - mn[0], fmaxf(mx[1] - mn[1], mx[2] - mn[2])) * 0.5f;
    medida.con_modelo++;
    if (!caja_visible(&vm, proy, mn, mx, holgura, fondo))
        return;
    medida.en_camara++;
    const int cerca = animado && hypotf(e->pos[0] - j->cam_ojo[0], e->pos[2] - j->cam_ojo[2]) < SIN_TINTA;
    modelo_contorno(!animado || cerca);
    ambiente_personaje(animado ? e->pos : NULL);
    sombra_personaje(j, cerca ? e->pos : NULL);
    modelo_dibujar(e->mod, animado ? &e->pose : NULL, &m, e->destello);
}

DEBIL void juego_dibujar(Juego *j, float aspecto)
{
    Escena *s = j->escena;
    const Mat4 proy = m4_perspectiva(j->cam_fov, aspecto, 0.3f, 200.0f), vista = m4_mirar(j->cam_ojo, j->cam_meta);
    const float fondo = s->niebla[1];
    float cielo[3];
    rend_camara(&vista, &proy);
    camara = m4_mul(proy, vista);
    dia_cielo(s->cielo, cielo);
    rend_niebla(s->niebla[0], fondo, rgba(cielo[0], cielo[1], cielo[2], 1));
    sol_poner(j);
    cielo_dibujar(j);
    modelo_luz(dia_luz());
    for (int i = 0; i < s->n; i++)
        for (int k = 0; k < s->ent[i].ncomp; k++)
            if (s->ent[i].comp[k].tipo->dibujar)
                s->ent[i].comp[k].tipo->dibujar(&s->ent[i], s->ent[i].comp[k].d, j);
    medida.en_camara = medida.con_modelo = 0;
    modelo_tiempo(j->t);
    mar_escena(j);
    sol_poner(j);
    ambiente_juntar(j);
    modelo_recorte(&vista, &proy, fondo);
    for (int agua = 0; agua < 2; agua++) {       /* el agua al final: deja ver lo de abajo */
        if (agua) {
            ambiente_personaje(NULL);
            matas_dibujar(j, &vista, &proy, fondo);
            sombras_pintar();
            agua_dibujar(j, &vista, &proy, fondo);
        }
        for (int i = 0; i < s->n; i++) {
            Entidad *e = &s->ent[i];
            if (e->mod && e->mod->agua == agua && !(j->jugando && e->oculta))
                dibujar_modelo(j, e, &vista, &proy, fondo);
        }
    }
    sombra_personaje(j, NULL);
    ambiente_personaje(NULL);
    modelo_luz((const float[3]){1, 1, 1});
    modelo_contorno(1);
    modelo_recorte(NULL, NULL, 0);
    ambiente_encima(j);
}

DEBIL int juego_libre(Juego *j, const Entidad *yo, float x, float z, float r)
{
    Escena *s = j->escena;
    for (int i = 0; i < s->n; i++) {
        Entidad *e = &s->ent[i];
        if (e == yo)
            continue;
        const float dx = x - e->pos[0], dz = z - e->pos[2];
        const float *suelo = entidad_comp(e, "Suelo");    /* ancho, largo, color[3], limite */
        if (suelo && ((const int *)suelo)[5] && (fabsf(dx) + r > suelo[0] * 0.5f || fabsf(dz) + r > suelo[1] * 0.5f))
            return 0;
        const float *radio = entidad_comp(e, "Colision"); /* radio, modelo */
        if (!radio)
            continue;
        if (((const int *)radio)[1] && e->mod) {          /* choca con la forma del modelo */
            const Huella *h = huella_de(e->mod, e->esc[0], entidad_comp(e, "Piso") ? HUELLA_PISABLE : HUELLA_DE);
            const float g = -e->rot[1] * GRAD, k = 1.0f / e->esc[0];
            if (h && huella_toca(h, (dx * cosf(g) + dz * sinf(g)) * k, (-dx * sinf(g) + dz * cosf(g)) * k, r * k))
                return 0;
        } else if (hypotf(dx, dz) < *radio * e->esc[0] + r) {
            return 0;
        }
    }
    return 1;
}
