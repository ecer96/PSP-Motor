/* Adornos: se juntan por cuadros de 6 m en una sola malla por textura, apoyada en el suelo.
   Un cuadro que no se ve se descarta entero, y con la distancia cada cuadro dibuja menos matas. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "luz.h"
#include "matas.h"
#include "plat.h"
#include "sombra.h"
#include "visible.h"

#define LADO 600                                     /* centímetros: más chico = más órdenes, más grande = más matas fuera de la vista */
#define CERCA 0.6f                                   /* hasta esta parte de `lejos` van todas */
#define MAX_VERT 60000
#define MAX_UNA 2048

typedef struct { short clase, malla; int n, nv1, ni1; Vert *v; unsigned short *idx; } Tanda;
typedef struct { short cx, cz; int listo, nt; Tanda *t; float min[3], max[3], hecha[8]; } Cuadro;

static Cuadro *cuadro;
static int ncuadro, cabe, repartido, bytes;
MedidaMatas matas_medida;
int matas_modo = 1;
static float una_alto[MAX_UNA];
static char una_hay[MAX_UNA];

static int cual(int v) { return v >= 0 ? v / LADO : -((-v + LADO - 1) / LADO); }

static int sirve(const ClaseMata *c, const MallaMod *s)
{
    return s->fijo >= 0 && s->grupo != 2 && !(s->flags & (MM_INVISIBLE | MM_AGUA | MM_MULTIPLICAR)) &&
           (!c->malla[0] || !strcmp(c->malla, s->nombre));
}

int matas_tris(int k)
{
    const Modelo *m = recursos_modelo(matas.c[k].modelo);
    int t = 0;
    for (int i = 0; m && i < m->nmallas; i++)
        if (sirve(&matas.c[k], &m->malla[i]))
            t += m->malla[i].ni / 3;
    return t;
}

static void soltar(Cuadro *q)
{
    for (int i = 0; i < q->nt; i++) {
        bytes -= q->t[i].n * (q->t[i].nv1 * (int)sizeof(Vert) + q->t[i].ni1 * 2);
        free(q->t[i].v);
        free(q->t[i].idx);
    }
    free(q->t);
    q->t = NULL;
    q->nt = q->listo = 0;
}

void matas_rehacer_en(float ax, float az, float bx, float bz)
{
    const float l = LADO / 100.0f;
    for (int i = ncuadro - 1; i >= 0; i--) {
        Cuadro *q = &cuadro[i];
        if (q->cx * l > bx || (q->cx + 1) * l < ax || q->cz * l > bz || (q->cz + 1) * l < az)
            continue;
        soltar(q);
        *q = cuadro[--ncuadro];
    }
    repartido = 0;
    memset(una_hay, 0, sizeof(una_hay));
}

void matas_rehacer(void) { matas_rehacer_en(-1e9f, -1e9f, 1e9f, 1e9f); }

/* Que haya un cuadro (sin armar) donde hay matas. */
static void repartir(void)
{
    int u = 0;
    for (int k = 0; k < matas.n; k++)
        for (int i = 0; i < matas.c[k].n; i++) {
            int cx = cual(matas.c[k].m[i].x), cz = cual(matas.c[k].m[i].z);
            if (u < ncuadro && cuadro[u].cx == cx && cuadro[u].cz == cz)
                continue;                            /* casi siempre es el mismo que el de antes */
            for (u = 0; u < ncuadro && (cuadro[u].cx != cx || cuadro[u].cz != cz); u++) {}
            if (u < ncuadro)
                continue;
            if (ncuadro == cabe) {
                Cuadro *mas = realloc(cuadro, (cabe + 32) * sizeof(Cuadro));
                if (!mas)
                    return;
                cuadro = mas;
                cabe += 32;
            }
            memset(&cuadro[ncuadro], 0, sizeof(Cuadro));
            cuadro[ncuadro].cx = (short)cx;
            cuadro[ncuadro++].cz = (short)cz;
        }
    repartido = 1;
}

static unsigned revuelto(const Mata *m)
{
    unsigned h = ((unsigned)(unsigned short)m->x << 16 | (unsigned short)m->z) * 2654435761u;
    return (h ^ h >> 15) * 2246822519u;
}

static int por_azar(const void *a, const void *b)
{
    unsigned x = revuelto(a), y = revuelto(b);
    return x < y ? -1 : x > y;
}

/* Altura donde se apoya: en una ladera se hunde un poco para que no quede volando de un lado. */
static float apoyo(Juego *j, const Mata *m, float ancho)
{
    Piso p;
    if (!juego_suelo(j, m->x * 0.01f, m->z * 0.01f, &p))
        return 0;
    float n = fmaxf(p.plana, 0.3f);
    return p.y - fminf(0.15f, ancho * 0.5f * sqrtf(fmaxf(0, 1 - n * n)) / n);
}

static void llenar(Cuadro *q, Tanda *t, const Modelo *mo, const Mata *m, const float *y, const LuzMalla *z)
{
    const MallaMod *s = &mo->malla[t->malla];
    const float *a = mo->reposo + s->fijo * 12;
    const float br = (s->color & 0xff) / 255.0f * z->brillo, bg = ((s->color >> 8) & 0xff) / 255.0f * z->brillo,
                bb = ((s->color >> 16) & 0xff) / 255.0f * z->brillo, ba = ((s->color >> 24) & 0xff) / 255.0f;
    Vert *v = t->v;
    unsigned short *id = t->idx;
    for (int i = 0; i < t->n; i++) {
        float e = m[i].esc * 0.01f, g = m[i].giro * GRAD, c = cosf(g), d = sinf(g);
        for (int k = 0; k < s->nv; k++, v++) {
            const VertMod *o = &s->v[k];
            float p[3], n[3], b[3];
            for (int r = 0; r < 3; r++) {
                p[r] = (a[r * 4] * o->p[0] + a[r * 4 + 1] * o->p[1] + a[r * 4 + 2] * o->p[2] + a[r * 4 + 3]) * e;
                n[r] = a[r * 4] * o->n[0] + a[r * 4 + 1] * o->n[1] + a[r * 4 + 2] * o->n[2];
            }
            luz_vertice(z, s->flags, (const float[3]){n[0] * c + n[2] * d, n[1], n[2] * c - n[0] * d}, b);
            float w[4] = {1, 1, 1, 1};
            if (s->flags & MM_COLOR_VERT)
                memcpy(w, o->w, sizeof(w));
            *v = (Vert){o->uv[0], o->uv[1], rgba(b[0] * br * w[0], b[1] * bg * w[1], b[2] * bb * w[2], ba * w[3]),
                        m[i].x * 0.01f + p[0] * c + p[2] * d, y[i] + p[1], m[i].z * 0.01f + p[2] * c - p[0] * d};
            const float w3[3] = {v->x, v->y, v->z};
            for (int r = 0; r < 3; r++) {
                q->min[r] = fminf(q->min[r], w3[r]);
                q->max[r] = fmaxf(q->max[r], w3[r]);
            }
        }
        for (int k = 0; k < s->ni; k++)
            *id++ = (unsigned short)(s->idx[k] + i * s->nv);
    }
    plat_cache(t->v, t->n * t->nv1 * (int)sizeof(Vert));
    plat_cache(t->idx, t->n * t->ni1 * 2);
}

static void armar(Juego *j, Cuadro *q, const LuzMalla *z)
{
    soltar(q);
    q->listo = 1;
    luz_cambio(z, q->hecha, 1);
    for (int r = 0; r < 3; r++) {
        q->min[r] = 1e9f;
        q->max[r] = -1e9f;
    }
    for (int k = 0; k < matas.n; k++) {
        const ClaseMata *c = &matas.c[k];
        const Modelo *mo = recursos_modelo(c->modelo);
        int n = 0;
        if (!mo)
            continue;
        for (int i = 0; i < c->n; i++)
            n += cual(c->m[i].x) == q->cx && cual(c->m[i].z) == q->cz;
        if (!n)
            continue;
        Mata *m = malloc(n * sizeof(Mata));
        float *y = malloc(n * sizeof(float));
        if (m && y) {
            n = 0;
            for (int i = 0; i < c->n; i++)
                if (cual(c->m[i].x) == q->cx && cual(c->m[i].z) == q->cz)
                    m[n++] = c->m[i];
            qsort(m, n, sizeof(Mata), por_azar);     /* así las primeras quedan repartidas en todo el cuadro */
            for (int i = 0; i < n; i++)
                y[i] = apoyo(j, &m[i], (mo->max[0] - mo->min[0]) * 0.5f * m[i].esc * 0.01f);
            for (int s = 0; s < mo->nmallas; s++) {
                const MallaMod *w = &mo->malla[s];
                if (!sirve(c, w) || !w->nv || !w->ni)
                    continue;
                const int caben = MAX_VERT / (w->nv > w->ni ? w->nv : w->ni);
                for (int de = 0; de < n && caben > 0; de += caben) {
                    Tanda *mas = realloc(q->t, (q->nt + 1) * sizeof(Tanda));
                    if (!mas)
                        break;
                    q->t = mas;
                    Tanda *t = &q->t[q->nt];
                    *t = (Tanda){(short)k, (short)s, n - de < caben ? n - de : caben, w->nv, w->ni, NULL, NULL};
                    t->v = plat_alinear(t->n * w->nv * (int)sizeof(Vert));
                    t->idx = plat_alinear(t->n * w->ni * 2);
                    if (!t->v || !t->idx) {          /* sin memoria: ese pedazo no sale, pero el juego sigue */
                        free(t->v);
                        free(t->idx);
                        break;
                    }
                    q->nt++;
                    bytes += t->n * (w->nv * (int)sizeof(Vert) + w->ni * 2);
                    llenar(q, t, mo, m + de, y + de, z);
                }
            }
        }
        free(m);
        free(y);
    }
}

/* Como si cada mata fuera un objeto de la escena: solo para comparar cuánto se ahorra. */
static void una_por_una(Juego *j, const Mat4 *vista, const Mat4 *proy, float fin)
{
    int o = 0;
    sombra_empezar(NULL, NULL, NULL);                /* como un objeto quieto: no proyecta */
    for (int k = 0; k < matas.n; k++) {
        const ClaseMata *c = &matas.c[k];
        Modelo *mo = recursos_modelo(c->modelo);
        for (int i = 0; mo && i < c->n && o < MAX_UNA; i++, o++) {
            float x = c->m[i].x * 0.01f, z = c->m[i].z * 0.01f, e = c->m[i].esc * 0.01f;
            if (hypotf(x - j->cam_ojo[0], z - j->cam_ojo[2]) > fin)
                continue;
            if (!una_hay[o]) {                       /* la altura se busca una vez, como al poner un objeto */
                una_alto[o] = apoyo(j, &c->m[i], 0);
                una_hay[o] = 1;
            }
            const float p[3] = {x, una_alto[o], z}, r[3] = {0, c->m[i].giro, 0}, t[3] = {e, e, e};
            Mat4 m = m4_trs(p, r, t);
            Mat4 vm = m4_mul(*vista, m);
            if (!caja_visible(&vm, proy, mo->min, mo->max, 0.05f, fin))
                continue;
            if (c->malla[0])
                modelo_dibujar_parte(mo, c->malla, &m);
            else
                modelo_dibujar(mo, NULL, &m, 0);
            matas_medida.plantas++;
        }
    }
}

/* Qué parte de sus matas dibuja un cuadro según su distancia al ojo; 0 = ninguna. */
static float parte_de(const Cuadro *q, const float ojo[3], float lejos)
{
    const float l = LADO * 0.01f, ax = q->cx * l, az = q->cz * l;
    const float dx = fmaxf(0, fmaxf(ax - ojo[0], ojo[0] - ax - l)), dz = fmaxf(0, fmaxf(az - ojo[2], ojo[2] - az - l));
    return fmaxf(0, fminf(1, (1 - sqrtf(dx * dx + dz * dz) / lejos) / (1 - CERCA)));
}

int matas_contar(const float ojo[3], const Mat4 *vista, const Mat4 *proy, float fin)
{
    int tris = 0;
    for (int i = 0; i < ncuadro; i++) {
        const Cuadro *q = &cuadro[i];
        const float parte = parte_de(q, ojo, fminf(matas.lejos, fin));
        if (parte > 0 && q->nt && caja_visible(vista, proy, q->min, q->max, 0, fin))
            for (int k = 0; k < q->nt; k++)
                tris += (int)ceilf(q->t[k].n * parte) * q->t[k].ni1 / 3;
    }
    return tris;
}

void matas_dibujar(Juego *j, const Mat4 *vista, const Mat4 *proy, float niebla_fin)
{
    const float lejos = j->jugando ? fminf(matas.lejos, niebla_fin) : 1e9f;      /* editando se ven todas */
    const Mat4 id = m4_identidad();
    matas_medida = (MedidaMatas){0, 0, 0, bytes};
    if (!matas_modo || !matas.n)
        return;
    if (matas_modo == 2) {
        una_por_una(j, vista, proy, lejos);
        return;
    }
    if (!repartido)
        repartir();
    LuzMalla z = luz_malla(&id, 0);
    int repintar = 2;                                /* si cambió la luz: pocos por cuadro, para que no brinque */
    rend_modelo(&id);
    for (int i = 0; i < ncuadro; i++) {
        Cuadro *q = &cuadro[i];
        const float parte = parte_de(q, j->cam_ojo, lejos);
        if (parte <= 0)
            continue;
        if (!q->listo)
            armar(j, q, &z);
        if (!q->nt || !caja_visible(vista, proy, q->min, q->max, 0, niebla_fin))
            continue;
        if (repintar && luz_cambio(&z, q->hecha, 0)) {
            armar(j, q, &z);
            repintar--;
        }
        for (int k = 0; k < q->nt; k++) {
            const Tanda *t = &q->t[k];
            Modelo *mo = recursos_modelo(matas.c[t->clase].modelo);
            if (!mo || t->malla >= mo->nmallas)
                continue;
            const MallaMod *s = &mo->malla[t->malla];
            const int n = (int)ceilf(t->n * parte);
            rend_textura(s->tex >= 0 && s->tex < mo->ntex ? mo->tex[s->tex] : NULL);
            rend_triangulos(t->v, n * t->nv1, t->idx, n * t->ni1,
                            ((s->flags & MM_TRANSPARENTE) ? R_MEZCLA | R_RECORTE_ALFA : 0) | ((s->flags & MM_DOBLE) ? R_AMBAS_CARAS : 0));
            matas_medida.plantas += n;
            matas_medida.tris += n * t->ni1 / 3;
            matas_medida.ordenes++;
        }
    }
    matas_medida.bytes = bytes;
}
