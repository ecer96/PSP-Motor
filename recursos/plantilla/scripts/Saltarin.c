/* Saltarin: ejemplo de script. Brinca en su lugar. Arrástralo a cualquier entidad. */
#include "motor.h"

typedef struct {
    float altura, velocidad;
    float t, base;          /* sin CAMPO: no salen en el inspector ni se guardan */
} Saltarin;

CAMPOS(Saltarin,
    CAMPO(Saltarin, altura, CT_FLOAT, 0, 5),
    CAMPO(Saltarin, velocidad, CT_FLOAT, 0, 20));

static void defecto(void *d)
{
    Saltarin *s = d;
    s->altura = 1;
    s->velocidad = 4;
}

static void iniciar(Entidad *e, void *d, Juego *j)
{
    Saltarin *s = d;
    s->base = e->pos[1];
    s->t = 0;
}

static void actualizar(Entidad *e, void *d, Juego *j, float dt)
{
    Saltarin *s = d;
    s->t += dt * s->velocidad;
    e->pos[1] = s->base + fabsf(sinf(s->t)) * s->altura;
}

SCRIPT(Saltarin, "Brinca en su lugar", defecto, iniciar, actualizar, NULL)
