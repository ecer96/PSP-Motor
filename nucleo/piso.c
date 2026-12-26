/* Por dónde se puede caminar: altura del suelo, escaleras, pendientes y agua honda. */
#include <math.h>
#include "juego.h"
#include "agua.h"
#include "ganchos.h"

#define CAIDA 1.0f               /* lo más que se baja de un paso */
#define PENDIENTE 0.743f         /* coseno de 42°: más parado que eso es pared */
#define ENTERRADA 0.6f           /* lo que puede taparla el borde del terreno y seguir siendo escalera */
#define HONDO 0.9f               /* agua que ya no se puede vadear */

/* La superficie más alta (hasta `tope`) de una entidad en el punto (x, z) del mundo. */
static int altura_de(const Entidad *e, float x, float z, float tope, float *alto, float *plana)
{
    float g = -e->rot[1] * GRAD, dx = x - e->pos[0], dz = z - e->pos[2];
    float lx = (dx * cosf(g) + dz * sinf(g)) / e->esc[0], lz = (-dx * sinf(g) + dz * cosf(g)) / e->esc[2];
    if (!modelo_altura(e->mod, lx, lz, (tope - e->pos[1]) / e->esc[1], alto, plana))
        return 0;
    *alto = *alto * e->esc[1] + e->pos[1];
    return 1;
}

static int buscar(Juego *j, float x, float z, float tope, Piso *p, int solo_suelo)
{
    Escena *s = j->escena;
    int hay = 0;
    p->y = 0;
    p->plana = 1;
    p->escalera = 0;
    if (!agua_nivel(x, z, &p->agua))
        p->agua = -1e9f;
    for (int i = 0; i < s->n; i++) {
        Entidad *e = &s->ent[i];
        if (!e->mod)
            continue;
        float y, n;
        if (e->mod->agua) {
            if (altura_de(e, x, z, 1e9f, &y, &n) && y > p->agua)
                p->agua = y;
            continue;
        }
        int suelo = entidad_comp(e, "Suelo") != NULL, piso = !suelo && !solo_suelo && entidad_comp(e, "Piso") != NULL;
        if (!suelo && !solo_suelo && piso_extra(e, x, z, &y) && y <= tope) {
            piso = 1;
            n = 1;
        } else if ((!suelo && !piso) || !altura_de(e, x, z, suelo ? 1e9f : tope, &y, &n)) {
            continue;
        }
        /* entre dos gana el más alto; una escalera un poco enterrada le gana al terreno */
        float mio = y + (piso ? ENTERRADA : 0), suyo = p->y + (p->escalera ? ENTERRADA : 0);
        if (hay && mio <= suyo)
            continue;
        hay = 1;
        p->y = y;
        p->plana = n;
        p->escalera = piso;
    }
    return hay;
}

int juego_piso(Juego *j, float x, float z, float tope, Piso *p) { return buscar(j, x, z, tope, p, 0); }
int juego_suelo(Juego *j, float x, float z, Piso *p) { return buscar(j, x, z, 1e9f, p, 1); }

int juego_pisable(Juego *j, const Entidad *yo, float x, float z, float *y)
{
    Piso aqui, alla;
    *y = yo->pos[1];
    if (!juego_piso(j, x, z, yo->pos[1] + PISO_ESCALON, &alla))
        return 1;                                /* escena sin suelo con relieve: como siempre */
    *y = alla.y;
    if (!juego_piso(j, yo->pos[0], yo->pos[2], yo->pos[1] + PISO_ESCALON, &aqui))
        return 1;
    int atorado = !aqui.escalera && aqui.plana < PENDIENTE;           /* si ya está en una pared, que pueda salir */
    if (!alla.escalera && alla.plana < PENDIENTE && !atorado)
        return 0;
    if (alla.y - yo->pos[1] > PISO_ESCALON && !atorado)
        return 0;
    if (yo->pos[1] - alla.y > CAIDA && !atorado && !piso_sin_limite(j))
        return 0;
    return alla.agua - alla.y < HONDO || alla.agua - alla.y <= aqui.agua - aqui.y;
}
