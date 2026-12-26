/* De ejemplo, para probar una escena caminando: Jugador (se mueve con el stick) y CamaraSeguir.
   Un proyecto puede traer los suyos con el mismo nombre en juego/. */
#include <math.h>
#include <stddef.h>
#include "../juego.h"

typedef struct { float vel_caminar, vel_correr, radio; } Jugador;
static const Campo C_JUGADOR[] = {
    {"vel_caminar", CT_FLOAT, offsetof(Jugador, vel_caminar), 0, 20, NULL},
    {"vel_correr", CT_FLOAT, offsetof(Jugador, vel_correr), 0, 30, NULL},
    {"radio", CT_FLOAT, offsetof(Jugador, radio), 0.05f, 3, NULL},
};
static void jugador_def(void *d) { *(Jugador *)d = (Jugador){1.6f, 4.2f, 0.3f}; }

static void jugador_act(Entidad *e, void *d, Juego *j, float dt)
{
    const Jugador *p = d;
    const float sx = j->pad.sx, sy = j->pad.sy, mag = hypotf(sx, sy), s = sinf(j->cam_giro), c = cosf(j->cam_giro);
    const int corre = mag > 0.75f;
    Piso piso;
    if (mag > 0.25f) {                           /* respecto a la cámara */
        const float mx = (sx * c + sy * s) / mag, mz = (sy * c - sx * s) / mag, v = (corre ? p->vel_correr : p->vel_caminar) * dt;
        const float ir[3][2] = {{mx * v, mz * v}, {mx * v, 0}, {0, mz * v}};
        float y;
        for (int k = 0; k < 3; k++) {            /* de frente, o resbalando por un lado */
            const float x = e->pos[0] + ir[k][0], z = e->pos[2] + ir[k][1];
            if (juego_libre(j, e, x, z, p->radio) && juego_pisable(j, e, x, z, &y)) {
                e->pos[0] = x;
                e->pos[2] = z;
                break;
            }
        }
        e->rot[1] = atan2f(mx, mz) / GRAD;
    }
    if (juego_piso(j, e->pos[0], e->pos[2], e->pos[1] + PISO_ESCALON, &piso))
        e->pos[1] += (piso.y - e->pos[1]) * (1 - expf(-18 * dt));
    entidad_animar(e, mag <= 0.25f ? "Quieto" : corre ? "Correr" : "Caminar", 1, 0, dt);
}

__attribute__((weak)) const TipoComp COMP_JUGADOR = {"Jugador", "Se mueve con el stick", sizeof(Jugador), C_JUGADOR, 3,
                                                     jugador_def, NULL, jugador_act, NULL};

typedef struct { float distancia, inclinacion, giro, suave; } Camara;
static const Campo C_CAMARA[] = {
    {"distancia", CT_FLOAT, offsetof(Camara, distancia), 2, 60, NULL},
    {"inclinacion", CT_FLOAT, offsetof(Camara, inclinacion), 5, 89, NULL},
    {"giro", CT_FLOAT, offsetof(Camara, giro), -180, 180, NULL},
    {"suave", CT_FLOAT, offsetof(Camara, suave), 0, 30, NULL},
};
static void camara_def(void *d) { *(Camara *)d = (Camara){10, 45, 0, 6}; }

static void camara_poner(const Entidad *e, const Camara *c, Juego *j, float k)
{
    const float a = c->inclinacion * GRAD, lejos = cosf(a) * c->distancia;
    j->cam_giro = c->giro * GRAD;
    for (int i = 0; i < 3; i++)
        j->cam_meta[i] += (e->pos[i] + (i == 1 ? 0.8f : 0) - j->cam_meta[i]) * k;
    j->cam_ojo[0] = j->cam_meta[0] + sinf(j->cam_giro) * lejos;
    j->cam_ojo[1] = j->cam_meta[1] + sinf(a) * c->distancia;
    j->cam_ojo[2] = j->cam_meta[2] + cosf(j->cam_giro) * lejos;
}

static void camara_ini(Entidad *e, void *d, Juego *j) { camara_poner(e, d, j, 1); }

static void camara_act(Entidad *e, void *d, Juego *j, float dt)
{
    Camara *c = d;
    c->giro += (((j->pad.botones & B_L) != 0) - ((j->pad.botones & B_R) != 0)) * 120 * dt;
    camara_poner(e, c, j, c->suave > 0 ? 1 - expf(-c->suave * dt) : 1);
}

__attribute__((weak)) const TipoComp COMP_CAMARA = {"CamaraSeguir", "La cámara sigue a esta entidad (L y R la giran)", sizeof(Camara), C_CAMARA, 4,
                                                    camara_def, camara_ini, camara_act, NULL};
