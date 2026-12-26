// Cuentas de editor/spline.cpp sin ventana: g++ -std=c++17 -O2 -o build/probar_spline herramientas/probar_spline.cpp editor/spline.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include "../editor/spline.h"

static int fallas;
static void ver(const char *que, bool bien, float v) { printf("%s %-46s %.4f\n", bien ? "bien " : "FALLA", que, v); fallas += !bien; }

int main()
{
    Rejilla r = {65, 65, -64, -64, 2}, q = {513, 513, -64, -64, 0.25f};
    std::vector<float> h0(65 * 65), d(65 * 65, 0);
    auto loma = [](float x, float z) { return 3 * sinf(x * 0.08f) + 2 * cosf(z * 0.1f); };
    for (int a = 0; a < 65; a++) for (int b = 0; b < 65; b++) h0[a * 65 + b] = loma(-64 + a * 2, -64 + b * 2);
    Altura suelo = loma;
    auto en = [&](float x, float z) {
        float i = (x + 64) / 2, j = (z + 64) / 2; int a = (int)i, b = (int)j; float u = i - a, v = j - b;
        auto h = [&](int m, int n) { return h0[m * 65 + n] + d[m * 65 + n]; };
        return h(a, b) * (1 - u) * (1 - v) + h(a + 1, b) * u * (1 - v) + h(a, b + 1) * (1 - u) * v + h(a + 1, b + 1) * u * v;
    };
    Spline s;
    s.pintura = "camino";
    for (float x : {-30.0f, -10.0f, 10.0f, 30.0f}) { PuntoSpline p; p.x = x; p.z = x * 0.3f + 6 * sinf(x); s.pts.push_back(p); }
    auto m = spline_muestras(s, suelo);
    float lejos = 0, salto = 0, quiebre = 0;
    for (auto &p : s.pts) { float c = 1e9f; for (auto &v : m) c = fminf(c, hypotf(v.x - p.x, v.z - p.z)); lejos = fmaxf(lejos, c); }
    for (size_t i = 1; i < m.size(); i++) salto = fmaxf(salto, hypotf(m[i].x - m[i - 1].x, m[i].z - m[i - 1].z));
    for (size_t i = 2; i < m.size(); i++)
        quiebre = fmaxf(quiebre, fabsf(remainderf(atan2f(m[i].z - m[i-1].z, m[i].x - m[i-1].x) - atan2f(m[i-1].z - m[i-2].z, m[i-1].x - m[i-2].x), 6.2831853f)));
    ver("pasa por sus puntos (m)", lejos < 0.01f, lejos);
    ver("sin saltos entre muestras (m)", salto < 1, salto);
    ver("sin quiebres (rad por muestra)", quiebre < 0.35f, quiebre);
    std::vector<float> de = d;
    spline_alturas(s, m, r, h0, d, 0, 64, 0, 64);
    float lado = 0, antes = 0, fuera = 0;
    Caja c = spline_caja(s, m, 2);
    for (size_t i = 4; i + 4 < m.size(); i += 3) {
        float x = m[i + 1].x - m[i - 1].x, z = m[i + 1].z - m[i - 1].z, l = hypotf(x, z); x /= l; z /= l;
        lado = fmaxf(lado, fabsf(en(m[i].x - z * 1.8f, m[i].z + x * 1.8f) - en(m[i].x + z * 1.8f, m[i].z - x * 1.8f)));
        antes = fmaxf(antes, fabsf(loma(m[i].x - z * 1.8f, m[i].z + x * 1.8f) - loma(m[i].x + z * 1.8f, m[i].z - x * 1.8f)));
    }
    for (int a = 0; a < 65; a++) for (int b = 0; b < 65; b++) {
        float x = -64 + a * 2, z = -64 + b * 2;
        if (x < c.ax || x > c.bx || z < c.az || z > c.bz) fuera = fmaxf(fuera, fabsf(d[a * 65 + b]));
    }
    printf("      desnivel de lado a lado del camino antes      %.4f\n", antes);
    ver("queda parejo de lado a lado (m)", lado < 0.35f && lado < antes, lado);
    ver("no toca nada fuera de su caja", fuera == 0, fuera);
    std::vector<float> dos = de;                // por partes debe dar lo mismo que de una vez
    spline_alturas(s, m, r, h0, dos, 0, 30, 0, 64);
    spline_alturas(s, m, r, h0, dos, 31, 64, 0, 64);
    float dif = 0;
    for (size_t i = 0; i < d.size(); i++) dif = fmaxf(dif, fabsf(d[i] - dos[i]));
    ver("por partes da lo mismo", dif == 0, dif);
    std::vector<unsigned char> p(2 * 513 * 513, 0);
    std::fill(p.begin(), p.begin() + 513 * 513, 200);
    spline_pintura(s, m, q, 2, 1, p, 0, 512, 0, 512);
    int centro = 255, pasa = 0; double area = 0;
    for (auto &v : m) centro = std::min<int>(centro, p[513 * 513 + (size_t)lroundf((v.x + 64) * 4) * 513 + lroundf((v.z + 64) * 4)]);
    for (int i = 0; i < 513 * 513; i++) { pasa += p[i] + p[513 * 513 + i] > 255; area += p[513 * 513 + i] / 255.0 / 16; }
    ver("el centro queda pintado del todo", centro == 255, centro);
    ver("entre pinturas no pasan del 100 %", pasa == 0, pasa);
    printf("      área pintada %.1f m2, largo x ancho %.1f\n", area, m.size() * 0.5 * 4);
    s.pts[0].fija = s.pts[1].fija = true; s.pts[0].alto = 2; s.pts[1].alto = 6;
    m = spline_muestras(s, suelo);
    int medio = 0; while (m[medio].seg == 0) medio++;
    ver("rampa: a la mitad del tramo va a la mitad (4 m)", fabsf(m[medio / 2].alto - 4) < 0.1f, m[medio / 2].alto);
    float brinco = 0;
    for (size_t i = 1; i < m.size(); i++) brinco = fmaxf(brinco, fabsf(m[i].alto - m[i - 1].alto));
    ver("sin escalones a lo largo (m)", brinco < 0.4f, brinco);
    Spline z; z.tipo = S_ZONA; z.recta = true; z.orilla = 2; z.pintura = "tierra";
    for (auto e : {std::pair<float, float>{-10, -10}, {10, -10}, {10, 10}, {0, 0}, {-10, 10}}) { PuntoSpline w; w.x = e.first; w.z = e.second; z.pts.push_back(w); }
    m = spline_muestras(z, suelo);
    d = de; std::fill(p.begin(), p.end(), 0);
    spline_alturas(z, m, r, h0, d, 0, 64, 0, 64);
    spline_pintura(z, m, q, 2, 1, p, 0, 512, 0, 512);
    area = 0; for (int i = 0; i < 513 * 513; i++) area += p[513 * 513 + i] / 255.0 / 16;
    ver("zona con muesca: pinta 300 m2", fabs(area - 300) < 6, area);
    ver("zona: adentro plano", fabsf(en(-6, -4) - en(6, -6)) < 0.01f, fabsf(en(-6, -4) - en(6, -6)));
    ver("zona: la muesca queda fuera (no cambia)", fabsf(en(0, 14) - loma(0, 14)) < 0.05f, fabsf(en(0, 14) - loma(0, 14)));
    // risco sobre suelo plano: sube 3 m de un lado, pared de 2 m, y vuelve en 10
    std::vector<float> plano(65 * 65, 0);
    h0 = plano; d = plano;
    Altura liso = [](float, float) { return 0.0f; };
    Spline k; k.tipo = S_RISCO; k.orilla = 2; k.fondo = 10; k.pintura = "roca";
    for (float x : {-30.0f, -12.0f, 8.0f, 30.0f}) { PuntoSpline w; w.x = x; w.z = 7 * sinf(x * 0.12f); w.ancho = 3; k.pts.push_back(w); }
    m = spline_muestras(k, liso);
    spline_alturas(k, m, r, h0, d, 0, 64, 0, 64);
    float bajo = 0, alto = 9, grados = 90;
    for (size_t i = 10; i + 10 < m.size(); i++) {
        float x = m[i + 1].x - m[i - 1].x, y = m[i + 1].z - m[i - 1].z, l = hypotf(x, y); x /= l; y /= l;
        auto de_lado = [&](float v) { return en(m[i].x + y * v, m[i].z - x * v); };     // v > 0: el lado que sube
        bajo = fmaxf(bajo, fabsf(de_lado(-3.5f)));
        alto = fminf(alto, de_lado(3));
        float g = 0;
        for (float v = -1.5f; v < 1.5f; v += 0.1f) g = fmaxf(g, atanf((de_lado(v + 0.1f) - de_lado(v)) / 0.1f) * 57.2958f);
        grados = fminf(grados, g);
    }
    ver("risco: abajo no cambia (m)", bajo < 0.05f, bajo);
    ver("risco: arriba sube casi 3 m", alto > 2.6f, alto);
    ver("risco: no se puede subir (más de 42 grados)", grados > 42, grados);
    ver("risco: lejos vuelve al suelo", fabsf(en(0, -30)) + fabsf(en(0, 30)) < 0.01f, fabsf(en(0, -30)) + fabsf(en(0, 30)));
    dos = plano; spline_alturas(k, m, r, h0, dos, 0, 20, 0, 64); spline_alturas(k, m, r, h0, dos, 21, 64, 0, 64);
    dif = 0; for (size_t i = 0; i < d.size(); i++) dif = fmaxf(dif, fabsf(d[i] - dos[i]));
    ver("risco: por partes da lo mismo", dif == 0, dif);
    c = spline_caja(k, m, 2); fuera = 0;
    for (int a = 0; a < 65; a++) for (int b = 0; b < 65; b++)
        if (-64 + a * 2 < c.ax || -64 + a * 2 > c.bx || -64 + b * 2 < c.az || -64 + b * 2 > c.bz) fuera = fmaxf(fuera, fabsf(d[a * 65 + b]));
    ver("risco: nada fuera de su caja", fuera == 0, fuera);
    d = plano; k.lado = true; spline_alturas(k, m, r, h0, d, 0, 64, 0, 64);
    ver("risco: del otro lado", en(m[60].x, m[60].z + 5) > 2 && fabsf(en(m[60].x, m[60].z - 5)) < 0.05f, en(m[60].x, m[60].z + 5));
    k.lado = false; k.cerrada = true; k.recta = true; k.pts.clear();
    for (auto e : {std::pair<float, float>{-16, -16}, {16, -16}, {16, 16}, {-16, 16}}) { PuntoSpline w; w.x = e.first; w.z = e.second; w.ancho = 3; k.pts.push_back(w); }
    m = spline_muestras(k, liso); d = plano; spline_alturas(k, m, r, h0, d, 0, 64, 0, 64);
    float esquina = fabsf(en(20, 20)) + fabsf(en(-20, 20)) + fabsf(en(20, -20)) + fabsf(en(-20, -20));
    ver("mesa cerrada: adentro 3 m, esquinas de fuera a 0", fabsf(en(0, 0) - 3) < 0.01f && fabsf(en(13, 13) - 3) < 0.01f && esquina < 0.01f, esquina);
    std::reverse(k.pts.begin(), k.pts.end()); m = spline_muestras(k, liso); d = plano; spline_alturas(k, m, r, h0, d, 0, 64, 0, 64);
    ver("mesa: igual dibujada al revés", fabsf(en(0, 0) - 3) < 0.01f, en(0, 0));
    // río cuesta arriba y abajo: hondo lo pedido y nunca de subida
    for (int a = 0; a < 65; a++) for (int b = 0; b < 65; b++) h0[a * 65 + b] = loma(-64 + a * 2, -64 + b * 2);
    Spline rio = s; rio.tipo = S_RIO; rio.fondo = 1.5f; rio.orilla = 3; rio.pintura = "arena";
    for (auto &w : rio.pts) { w.fija = false; w.ancho = 6; }
    m = spline_muestras(rio, suelo); d = plano; spline_alturas(rio, m, r, h0, d, 0, 64, 0, 64);
    float sube = 0, falta = 0, hay = 9; bool reves = m.back().alto > m[0].alto;
    for (size_t i = 1; i < m.size(); i++) sube = fmaxf(sube, (m[i].alto - m[i - 1].alto) * (reves ? -1 : 1));
    for (size_t i = 6; i + 6 < m.size(); i++) { float h = m[i].alto - en(m[i].x, m[i].z); falta = fmaxf(falta, 1.5f - h); hay = fminf(hay, h); }
    ver("río: nunca va de subida", sube <= 0, sube);
    ver("río: el fondo llega a su hondura", falta < 0.25f, hay);
    {   // orilla gastada: ondula, pero cubre más o menos lo mismo y no se sale de su caja
        Spline g = s; g.gasta = 0; g.pintura = "tierra";
        auto mg = spline_muestras(g, suelo);
        const Rejilla q = {513, 513, -64, -64, 0.25f};
        std::vector<unsigned char> lisa(513 * 513, 0), gastada = lisa;
        spline_pintura(g, mg, q, 1, 0, lisa, 0, 512, 0, 512);
        g.gasta = 1;
        spline_pintura(g, mg, q, 1, 0, gastada, 0, 512, 0, 512);
        Caja cj = spline_caja(g, mg, 0.25f);
        double al = 0, ag = 0, cambia = 0, sale = 0;
        for (int a = 0; a < 513; a++) for (int b = 0; b < 513; b++) {
            const int o = a * 513 + b; const float x = -64 + a * 0.25f, y = -64 + b * 0.25f;
            al += lisa[o]; ag += gastada[o]; cambia += abs(lisa[o] - gastada[o]);
            if (gastada[o] && (x < cj.ax || x > cj.bx || y < cj.az || y > cj.bz)) sale++;
        }
        ver("orilla gastada: cambia la orilla", cambia / al > 0.08, (float)(cambia / al));
        ver("orilla gastada: cubre lo mismo (±12 %)", fabs(ag / al - 1) < 0.12, (float)(ag / al));
        ver("orilla gastada: nada fuera de su caja", sale == 0, (float)sale);
        g.gasta = 0.75f;
        ver("orilla gastada: se guarda", splines_de_texto(splines_a_texto({g}))[0].gasta == 0.75f && splines_de_texto(splines_a_texto({g}))[0].pintura == "tierra", 0.75f);
        ver("lee los archivos de riscos", splines_de_texto("curva2 2 1 0 0 1 2 0 12 1 0 1 roca\n1 2 3 4 0\n")[0].fondo == 12 && splines_de_texto("curva2 2 1 0 0 1 2 0 12 1 0 1 roca\n1 2 3 4 0\n")[0].pintura == "roca", 12);
    }
    std::string t = splines_a_texto({s, z, k, rio});
    ver("lee los archivos de antes", splines_de_texto("curva 1 1 0 0 1 2 0 1 tierra\n1 2 3 4 0\n").size() == 1 && splines_de_texto("curva 1 1 0 0 1 2 0 1 tierra\n1 2 3 4 0\n")[0].pintura == "tierra", 1);
    ver("se guarda y se lee igual", splines_a_texto(splines_de_texto(t)) == t, 0);
    PuntoSpline uno; Spline chica; chica.pts = {uno};
    m = spline_muestras(chica, suelo); spline_alturas(chica, m, r, h0, d, 0, 64, 0, 64);
    chica.pts = {uno, uno, uno}; chica.cerrada = true;
    m = spline_muestras(chica, suelo); d = de; spline_alturas(chica, m, r, h0, d, 0, 64, 0, 64);
    bool sano = true; for (float v : d) sano = sano && std::isfinite(v);
    ver("puntos encimados no rompen", sano, 0);
    printf("%d fallas\n", fallas);
    return fallas != 0;
}
