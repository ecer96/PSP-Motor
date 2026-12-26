/* Lista de componentes que el editor ofrece para arrastrar. Uno del motor: escribir su
   TipoComp en un .c de comps/ y agregarlo aquí. Un proyecto agrega los suyos con juego_componentes (ganchos.h) o con sus scripts,
   que entran solos con comp_poner_scripts. */
#include <string.h>
#include "../ganchos.h"

extern const TipoComp COMP_JUGADOR, COMP_CAMARA, COMP_ANIMADOR, COMP_COLISION, COMP_FORMA, COMP_SUELO, COMP_PISO;
extern const TipoComp COMP_GIRAR, COMP_SOL, COMP_CIELO, COMP_LUZ;

const TipoComp *const COMPONENTES[] = {
    &COMP_JUGADOR, &COMP_CAMARA, &COMP_ANIMADOR, &COMP_COLISION, &COMP_FORMA, &COMP_SUELO, &COMP_PISO,
    &COMP_GIRAR, &COMP_SOL, &COMP_CIELO, &COMP_LUZ,
};
const int NUM_COMPONENTES = sizeof(COMPONENTES) / sizeof(COMPONENTES[0]);

#define MAX_SCRIPTS 64
static const TipoComp *scripts[MAX_SCRIPTS];
static int nscripts;

void comp_poner_scripts(const TipoComp *const *lista, int n)
{
    nscripts = n < MAX_SCRIPTS ? n : MAX_SCRIPTS;
    for (int i = 0; i < nscripts; i++)
        scripts[i] = lista[i];
}

static const TipoComp *const *del_juego(int *n)
{
    *n = 0;
    return juego_componentes(n);
}

int comp_total(void)
{
    int n;
    del_juego(&n);
    return NUM_COMPONENTES + n + nscripts;
}

int comp_es_script(int i) { return i >= comp_total() - nscripts; }

const TipoComp *comp_n(int i)
{
    int n;
    const TipoComp *const *juego = del_juego(&n);
    if (i < 0 || i >= NUM_COMPONENTES + n + nscripts)
        return NULL;
    return i < NUM_COMPONENTES ? COMPONENTES[i] : i < NUM_COMPONENTES + n ? juego[i - NUM_COMPONENTES] : scripts[i - NUM_COMPONENTES - n];
}

const TipoComp *comp_buscar(const char *nombre)
{
    for (int i = 0; i < comp_total(); i++)
        if (strcmp(comp_n(i)->nombre, nombre) == 0)
            return comp_n(i);
    return NULL;
}
