// Splines del terreno: caminos, zonas, riscos y ríos que mueven y pintan el suelo. Son una capa aparte: lo esculpido y
// pintado con el pincel queda debajo, y al mover un punto se vuelve a calcular. Aquí solo están las cuentas (sin
// ventanas); el ratón y la ventana están en spline_ui.cpp y el archivo, en terreno_datos.cpp.
#pragma once

#include <functional>
#include <string>
#include <vector>

enum { S_CAMINO, S_ZONA, S_RISCO, S_RIO };

struct PuntoSpline { float x = 0, z = 0, alto = 0, ancho = 4; bool fija = false; };
// fija: a esa altura; si no, la del suelo. En un risco, ancho son los metros que sube.

struct Spline {
    int tipo = S_CAMINO;
    std::string pintura;                // assets/pinturas/<nombre>.png, "" = no pinta
    bool recta = false, cerrada = false, fija = false;      // fija y nivel: la altura de una zona
    float empareja = 1, orilla = 3, nivel = 0;              // orilla: metros para volver al suelo de antes (risco: lo que mide la pared vista desde arriba)
    float fondo = 12;                   // risco: metros en que lo alto vuelve al suelo; río: qué tan hondo
    float gasta = 0;                    // metros que la orilla pintada entra y sale, para que no se vea cortada
    bool lado = false, baja = true;     // risco: sube del otro lado (cerrado: se hunde); río: nunca va de subida
    bool agua = true;                   // río: con agua, a tantos metros bajo la orilla y corriendo a tantos por segundo
    float agua_baja = 0.3f, corriente = 1;
    std::vector<PuntoSpline> pts;

    bool en_vuelta() const { return (tipo == S_ZONA || cerrada) && pts.size() > 2; }
    bool lista() const { return pts.size() > (tipo == S_ZONA ? 2u : 1u); }
};

struct Muestra { float x, z, alto, ancho; int seg; };       // cada medio metro; seg: después de qué punto va
struct Caja {
    float ax = 1e9f, az = 1e9f, bx = -1e9f, bz = -1e9f;
    bool vacia() const { return ax > bx; }
    void juntar(const Caja &o);
    bool toca(const Caja &o) const { return ax <= o.bx && o.ax <= bx && az <= o.bz && o.az <= bz; }
};
struct Rejilla { int nx, nz; float x0, z0, paso; };         // puntos [x * nz + z]
typedef std::function<float(float, float)> Altura;          // la del suelo sin splines

std::vector<Muestra> spline_muestras(const Spline &s, const Altura &suelo);
float ruido_suelo(float x, float z);                       // manchas de 0 a 1, siempre las mismas en cada lugar
float spline_medio(const Spline &s, float ancho);            // de la línea a la orilla
Caja spline_caja(const Spline &s, const std::vector<Muestra> &m, float paso);       // hasta dónde cambia algo
// d: metros de más sobre h0. Solo toca los puntos a0..a1, b0..b1.
void spline_alturas(const Spline &s, const std::vector<Muestra> &m, const Rejilla &r, const std::vector<float> &h0,
                    std::vector<float> &d, int a0, int a1, int b0, int b1);
// p: cuánto cubre cada una de las n pinturas; cual: la de esta curva.
void spline_pintura(const Spline &s, const std::vector<Muestra> &m, const Rejilla &r, int n, int cual,
                    std::vector<unsigned char> &p, int a0, int a1, int b0, int b1);

std::string splines_a_texto(const std::vector<Spline> &v);
std::vector<Spline> splines_de_texto(const std::string &t);
