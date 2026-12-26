/* Escena, entidades y componentes (como GameObject + MonoBehaviour de Unity). */
#ifndef ESCENA_H
#define ESCENA_H

#include "modelo.h"

#define MAX_COMPS 8
#define MAX_TEXTO 48

typedef struct Entidad Entidad;
typedef struct Juego Juego;

typedef enum { CT_FLOAT, CT_INT, CT_BOOL, CT_TEXTO, CT_COLOR } TipoCampo;

/* Un valor del componente que se ve y se edita en el inspector y se guarda en la escena. */
typedef struct {
    const char *nombre;
    TipoCampo tipo;
    int offset;                  /* offsetof en los datos del componente */
    float min, max;              /* para el arrastre del inspector (0, 0 = libre) */
    const char *opciones;        /* CT_INT con nombres: "uno\0dos\0" (lista en el inspector) */
} Campo;

typedef struct TipoComp {
    const char *nombre;
    const char *ayuda;
    int tam;
    const Campo *campos;
    int ncampos;
    void (*defecto)(void *d);
    void (*iniciar)(Entidad *e, void *d, Juego *j);
    void (*actualizar)(Entidad *e, void *d, Juego *j, float dt);
    void (*dibujar)(Entidad *e, void *d, Juego *j);
} TipoComp;

typedef struct {
    const TipoComp *tipo;
    void *d;
} Comp;

struct Entidad {
    char nombre[MAX_TEXTO];
    char modelo[MAX_TEXTO];      /* nombre del .mpsp en importado/ ("" = sin modelo) */
    char prefab[MAX_TEXTO];      /* de qué prefab es copia ("" = de ninguno) */
    Modelo *mod;
    Pose pose;
    int anim_puesta;             /* algún componente animó este cuadro */
    float pos[3], rot[3], esc[3];
    float destello;
    int oculta;                  /* jugando: no se dibuja (no está aquí) */
    Comp comp[MAX_COMPS];
    int ncomp;
    char *crudo;                 /* líneas «comp» de scripts que no se cargaron: se guardan igual */
};

typedef struct {
    Entidad *ent;
    int n, cap;
    float cielo[3];
    float niebla[2];
    float luz[3];                /* tiñe a los personajes y modelos con luz toon (interiores, noche) */
} Escena;

/* registro (comps/registro.c): los del motor y los scripts del proyecto */
extern const TipoComp *const COMPONENTES[];
extern const int NUM_COMPONENTES;
const TipoComp *comp_buscar(const char *nombre);
int comp_total(void);                            /* del motor + scripts */
const TipoComp *comp_n(int i);
int comp_es_script(int i);
void comp_poner_scripts(const TipoComp *const *lista, int n);   /* reemplaza los scripts */

/* recursos: modelos cargados una vez y compartidos */
void recursos_carpeta(const char *carpeta);     /* la del proyecto (con importado/) */
const char *recursos_dir(void);
Modelo *recursos_modelo(const char *nombre);
void recursos_olvidar(const char *nombre);      /* tras reimportar */
int recursos_bytes(void);
/* Al cambiar de escena: libera los modelos que la escena s no usa (los comunes se quedan). */
void recursos_limpiar(const Escena *s);

void escena_iniciar(Escena *s);
void escena_vaciar(Escena *s);
Entidad *escena_agregar(Escena *s, const char *nombre);
void escena_quitar(Escena *s, int i);
Entidad *escena_buscar(Escena *s, const char *nombre);
Entidad *escena_duplicar(Escena *s, int i);
void entidad_modelo(Entidad *e, const char *modelo);
void *entidad_agregar_comp(Entidad *e, const TipoComp *t);
void entidad_quitar_comp(Entidad *e, int i);
void *entidad_comp(Entidad *e, const char *tipo);
Mat4 entidad_matriz(const Entidad *e);
/* Dónde está ese hueso ahora, en el mundo. 0 si no lo tiene. */
int entidad_hueso(Entidad *e, const char *hueso, float p[3]);
/* La matriz que lleva algo pegado a ese hueso (hecho en el espacio de la malla en reposo) al mundo. */
int entidad_hueso_mat(Entidad *e, const char *hueso, Mat4 *m);
/* El componente pide una animación por nombre (si el modelo la tiene). */
void entidad_animar(Entidad *e, const char *anim, int bucle, int reiniciar, float dt);

/* Texto .escena (lo que se guarda en disco). escena_a_texto devuelve memoria de malloc. */
char *escena_a_texto(const Escena *s);
int escena_de_texto(Escena *s, const char *texto);
int escena_guardar(const Escena *s, const char *ruta);
int escena_cargar(Escena *s, const char *ruta);

#endif
