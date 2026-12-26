// Editor de terrenos: los datos (terreno_datos.cpp) y el pincel con su ventana (terreno.cpp).
// Lo que se esculpe y pinta va en <suelo>.esculpido; el formato está en herramientas/esculpido.py.
#pragma once

#include <string>
#include <vector>

#include "editor.h"
#include "spline.h"

extern "C" {
#include "../nucleo/matas.h"
}

struct Terreno {
    struct Imagen { std::string nombre; int w = 0, h = 0; float x0 = 0, x1 = 0, z0 = 0, z1 = 0; std::vector<unsigned char> px; };
    struct Paso { std::vector<float> d; std::vector<unsigned char> p; bool es_curva = false; std::vector<Spline> curvas; std::string matas; };   // uno de los cuatro

    std::string modelo;                 // suelo_<escena>, o vacío si no hay terreno abierto
    Modelo *mod = nullptr;              // el cargado (cambia al reimportarse)
    int nx = 0, nz = 0;                 // puntos de altura
    float x0 = 0, z0 = 0, paso = 1;
    std::vector<float> h0, gx0, gz0;    // altura y pendiente sin esculpir
    std::vector<float> d;               // metros de más en cada punto [x * nz + z]
    int px = 0, pz = 0;                 // puntos de pintura, cada qpaso metros
    float qpaso = 0.25f;
    std::vector<Imagen> pinturas, cuadros, pinceles;
    std::vector<unsigned char> p;       // cuánto cubre cada pintura [pintura][x * pz + z]
    std::vector<Spline> curvas;         // encima de lo de arriba, en orden
    std::vector<float> df;              // d y p con las curvas: lo que se ve, se guarda y llega al juego
    std::vector<unsigned char> pf;
    bool sucio = false;
    std::vector<Paso> atras, adelante;

    float alto(int a, int b) const { return h0[a * nz + b] + df[a * nz + b]; }
    float natural(float x, float z) const { return en(h0, x, z) + en(d, x, z); }      // sin curvas
    Rejilla rejilla() const { return {nx, nz, x0, z0, paso}; }
    float en(const std::vector<float> &m, float x, float z) const;     // valor entre puntos
    void alturas(int a0, int a1, int b0, int b1);                      // pasa esa parte al modelo
    void componer(float ax, float az, float bx, float bz);             // y repinta ese rectángulo
    void todo() { alturas(0, nx - 1, 0, nz - 1); componer(-1e9f, -1e9f, 1e9f, 1e9f); }
};

extern Terreno terr;

std::string terreno_archivo(const std::string &modelo, const char *ext);
Entidad *terreno_entidad();                                 // la del Suelo con modelo de terreno
bool terreno_abrir();
bool terreno_escribir();
// Un toque de pincel de dt segundos. objetivo: altura para aplanar. pintura: -1 = quitar pintura.
enum { T_SUBIR, T_BAJAR, T_ALISAR, T_APLANAR, T_RESTAURAR, T_PINTAR, T_SPLINE, T_ADORNOS };
struct Pincel { int modo = T_SUBIR, pintura = 0; float radio = 6, fuerza = 0.5f; bool mover_cosas = true;
                int forma = 0; bool girar = true; float varia = 0.25f, giro = 0; unsigned semilla = 0; };     // forma: ver pincel_formas.cpp
extern Pincel pin;                                          // el de la mano
void terreno_toque(const Pincel &c, float x, float z, float dt, float objetivo);
void terreno_paso(bool es_pintura);                         // guarda cómo estaba, para deshacer
void terreno_paso_curvas(const std::vector<Spline> &antes);
void terreno_paso_adornos();
void terreno_modo(int modo);                                // T_…
void terreno_recalcular(const Caja &c);                     // cambió algo de las curvas ahí
// pincel_formas.cpp
int formas_total();
const char *forma_nombre(int f);
float forma_peso(int f, float u, float v, unsigned semilla);
bool forma_estampar(Pincel &c, float x, float z, bool empieza);
void formas_ventana();
// matas_ui.cpp (x, z del mundo)
std::string adornos_texto();
void adornos_poner_texto(const std::string &t);
int adornos_agregar(const std::string &modelo, const std::string &malla);
int adornos_toque(float x, float z, float radio, float dt, bool borrar);     // cuántos puso o quitó
void adornos_elegir(int solo, float por_m2);                // marca solo ese; para las pruebas
int adornos_limpiar();
void adornos_ventana();
// agua_ui.cpp
void agua_de_curvas();                                      // cambió el cauce: se hace otra vez
bool agua_ventana(Spline &s);
// spline_ui.cpp
void curvas_raton(bool encima);
void curvas_dibujar();
void curvas_ventana();
void curvas_soltar();                                       // nada elegido
void curvas_nueva(int tipo);                                // S_CAMINO o S_ZONA, y queda elegida
bool curvas_arrastrando();
