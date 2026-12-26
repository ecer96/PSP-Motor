#include "spline.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

static const float CADA = 0.5f;                 // metros entre muestras
static const float LISO = 4;                    // un camino que sigue al suelo promedia las lomas a esta distancia
static const float DIFUSA = 0.6f;               // lo que tarda la pintura en irse

void Caja::juntar(const Caja &o)
{
    ax = fminf(ax, o.ax); az = fminf(az, o.az);
    bx = fmaxf(bx, o.bx); bz = fmaxf(bz, o.bz);
}

float spline_medio(const Spline &s, float ancho) { return s.tipo == S_CAMINO || s.tipo == S_RIO ? ancho / 2 : 0; }

static float suave(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

static float mezcla(float a, float b, float t) { return a + (b - a) * t; }

static float azar2(int x, int z)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)z * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return (h ^ h >> 16) / 4294967295.0f;
}

float ruido_suelo(float x, float z)
{
    float s = 0, peso = 0.62f;
    for (int o = 0; o < 2; o++, x = x * 2.3f + 17, z = z * 2.3f + 5, peso = 0.38f) {
        const float fx = floorf(x), fz = floorf(z), u = suave(x - fx), v = suave(z - fz);
        const int a = (int)fx, b = (int)fz;
        s += peso * (mezcla(mezcla(azar2(a, b), azar2(a + 1, b), u), mezcla(azar2(a, b + 1), azar2(a + 1, b + 1), u), v));
    }
    return s;
}

// Catmull-Rom centrípeta: pasa por los puntos y no hace rizos aunque queden muy juntos.
static void curva(const PuntoSpline q[4], float t, float &x, float &z)
{
    float k[4] = {0};
    for (int i = 1; i < 4; i++) k[i] = k[i - 1] + fmaxf(1e-3f, sqrtf(hypotf(q[i].x - q[i - 1].x, q[i].z - q[i - 1].z)));
    float u = mezcla(k[1], k[2], t), px[4], pz[4];
    for (int i = 0; i < 4; i++) { px[i] = q[i].x; pz[i] = q[i].z; }
    for (int g = 1; g < 4; g++)
        for (int i = 0; i + g < 4; i++) {
            // la última vuelta se interpola solo entre los dos del centro
            int a = g == 3 ? 1 : i, b = g == 3 ? 2 : i + g;
            float w = (u - k[a]) / (k[b] - k[a]);
            px[i] = mezcla(px[i], px[i + 1], w);
            pz[i] = mezcla(pz[i], pz[i + 1], w);
        }
    x = px[0];
    z = pz[0];
}

std::vector<Muestra> spline_muestras(const Spline &s, const Altura &suelo)
{
    std::vector<Muestra> m;
    const int n = (int)s.pts.size();
    const bool vuelta = s.en_vuelta();
    if (!n)
        return m;
    auto punto = [&](int i) {
        if (vuelta) return s.pts[(i + n) % n];
        if (i >= 0 && i < n) return s.pts[i];
        PuntoSpline a = s.pts[i < 0 ? 0 : n - 1];                   // uno de más en cada punta, de frente
        const PuntoSpline &b = s.pts[i < 0 ? std::min(1, n - 1) : std::max(0, n - 2)];
        a.x += a.x - b.x;
        a.z += a.z - b.z;
        return a;
    };
    const int tramos = vuelta ? n : n - 1;
    for (int i = 0; i < tramos; i++) {
        PuntoSpline q[4] = {punto(i - 1), punto(i), punto(i + 1), punto(i + 2)};
        int pasos = std::clamp((int)ceilf(hypotf(q[2].x - q[1].x, q[2].z - q[1].z) / CADA), 1, 400);
        for (int k = 0; k < pasos; k++) {
            float t = (float)k / pasos;
            Muestra v = {0, 0, 0, mezcla(q[1].ancho, q[2].ancho, t), i};
            if (s.recta) { v.x = mezcla(q[1].x, q[2].x, t); v.z = mezcla(q[1].z, q[2].z, t); }
            else curva(q, t, v.x, v.z);
            m.push_back(v);
        }
    }
    const PuntoSpline &f = s.pts[vuelta ? 0 : n - 1];
    m.push_back({f.x, f.z, 0, f.ancho, std::max(0, tramos - 1)});
    const int nm = (int)m.size();
    if (s.tipo == S_ZONA) {                     // plana: a su nivel, o al promedio de sus puntos
        float y = 0;
        for (auto &p : s.pts) y += suelo(p.x, p.z) / n;
        for (auto &v : m) v.alto = s.fija ? s.nivel : y;
        return m;
    }
    std::vector<float> g(nm), l(nm);
    for (int i = 0; i < nm; i++) g[i] = suelo(m[i].x, m[i].z);
    const int r = (int)(LISO / CADA);
    for (int i = 0; i < nm; i++) {
        float y = 0;
        int c = 0;
        for (int k = -r; k <= r; k++) {
            int j = i + k;
            if (vuelta) j = (j % (nm - 1) + nm - 1) % (nm - 1);
            if (j >= 0 && j < nm) { y += g[j]; c++; }
        }
        l[i] = y / c;
    }
    std::vector<int> primera(tramos + 1, nm - 1);
    for (int i = nm - 2; i >= 0; i--) primera[m[i].seg] = i;
    for (int i = 0; i < nm; i++) {
        const int k = m[i].seg, a = primera[k], b = primera[k + 1];
        const PuntoSpline p = punto(k), q = punto(k + 1);
        const float t = b > a ? (float)(i - a) / (b - a) : 0;
        // entre dos alturas fijas sube parejo; si no, sigue al suelo y se acomoda a la que sea fija
        m[i].alto = p.fija && q.fija ? mezcla(p.alto, q.alto, t)
                                     : l[i] + mezcla(p.fija ? p.alto - l[a] : 0, q.fija ? q.alto - l[b] : 0, t);
    }
    if (s.tipo == S_RIO && s.baja && !vuelta) {     // desde la punta más alta, nunca vuelve a subir
        const bool reves = m[nm - 1].alto > m[0].alto;
        float y = 1e9f;
        for (int i = 0; i < nm; i++) {
            Muestra &v = m[reves ? nm - 1 - i : i];
            v.alto = y = fminf(y, v.alto);
        }
    }
    return m;
}

static float pared(const Spline &s, float paso) { return fmaxf(s.orilla, paso); }

Caja spline_caja(const Spline &s, const std::vector<Muestra> &m, float paso)
{
    Caja c;
    for (auto &v : m) {
        float r = spline_medio(s, v.ancho) + s.orilla + s.gasta + paso * 2 + DIFUSA + (s.tipo == S_RISCO ? s.fondo + pared(s, paso) : 0);
        c.juntar({v.x - r, v.z - r, v.x + r, v.z + r});
    }
    return c;
}

// Metros hasta la orilla de la curva en cada punto (negativo adentro) y la altura que ahí le toca.
// En un risco: cuánto sube ahí, de qué lado de la línea está (1 o -1) y cuánto se pasa de las puntas.
struct Campo { int a0, a1, b0, b1; std::vector<float> e, alto, sube, lado, pasa; };

static bool medir(const Spline &s, const std::vector<Muestra> &m, const Rejilla &r, float alcance, int a0, int a1, int b0, int b1, Campo &c)
{
    if (!s.lista() || m.size() < 2)
        return false;
    Caja j;
    for (auto &v : m) {
        float k = spline_medio(s, v.ancho) + alcance;
        j.juntar({v.x - k, v.z - k, v.x + k, v.z + k});
    }
    auto indice = [&](float v, float cero, int tope) { return (int)std::clamp(floorf((v - cero) / r.paso), -1.0f, (float)tope); };
    c.a0 = std::max({a0, 0, indice(j.ax, r.x0, r.nx)}); c.a1 = std::min({a1, r.nx - 1, indice(j.bx, r.x0, r.nx) + 1});
    c.b0 = std::max({b0, 0, indice(j.az, r.z0, r.nz)}); c.b1 = std::min({b1, r.nz - 1, indice(j.bz, r.z0, r.nz) + 1});
    if (c.a0 > c.a1 || c.b0 > c.b1)
        return false;
    const int w = c.b1 - c.b0 + 1;
    c.e.assign((size_t)(c.a1 - c.a0 + 1) * w, 1e9f);
    c.alto.assign(c.e.size(), m[0].alto);
    const bool risco = s.tipo == S_RISCO, vuelta = s.en_vuelta();
    const int nm = (int)m.size(), tramos = nm - 1;
    float medio = 0;
    if (risco) {
        for (auto &p : s.pts) medio += p.ancho / s.pts.size();
        c.sube.assign(c.e.size(), medio);
        c.lado.assign(c.e.size(), 1);
        c.pasa.assign(c.e.size(), 0);
    }
    auto normal = [&](int i, float &nx, float &nz) {            // hacia la izquierda del tramo i
        i = (i + tramos) % tramos;
        float dx = m[i + 1].x - m[i].x, dz = m[i + 1].z - m[i].z, l = fmaxf(hypotf(dx, dz), 1e-6f);
        nx += dz / l;
        nz -= dx / l;
    };
    for (size_t i = 0; i + 1 < m.size(); i++) {
        const Muestra &p = m[i], &q = m[i + 1];
        const float ra = spline_medio(s, p.ancho), rb = spline_medio(s, q.ancho), k = fmaxf(ra, rb) + alcance;
        const float dx = q.x - p.x, dz = q.z - p.z, l2 = fmaxf(dx * dx + dz * dz, 1e-9f);
        int u0 = std::max(c.a0, indice(fminf(p.x, q.x) - k, r.x0, r.nx)), u1 = std::min(c.a1, indice(fmaxf(p.x, q.x) + k, r.x0, r.nx) + 1);
        int v0 = std::max(c.b0, indice(fminf(p.z, q.z) - k, r.z0, r.nz)), v1 = std::min(c.b1, indice(fmaxf(p.z, q.z) + k, r.z0, r.nz) + 1);
        for (int a = u0; a <= u1; a++)
            for (int b = v0; b <= v1; b++) {
                float x = r.x0 + a * r.paso - p.x, z = r.z0 + b * r.paso - p.z;
                float t = std::clamp((x * dx + z * dz) / l2, 0.0f, 1.0f);
                float e = hypotf(x - dx * t, z - dz * t) - mezcla(ra, rb, t);
                size_t o = (size_t)(a - c.a0) * w + b - c.b0;
                if (e >= c.e[o])
                    continue;
                c.e[o] = e;
                c.alto[o] = mezcla(p.alto, q.alto, t);
                if (!risco)
                    continue;
                const int n = (int)i;
                float nx = 0, nz = 0;
                normal(n, nx, nz);              // en una esquina manda el promedio de sus dos tramos
                if (t <= 0 && (n > 0 || vuelta)) normal(n - 1, nx, nz);
                if (t >= 1 && (n + 1 < tramos || vuelta)) normal(n + 1, nx, nz);
                c.lado[o] = (x - dx * t) * nx + (z - dz * t) * nz >= 0 ? 1.0f : -1.0f;
                c.sube[o] = vuelta ? medio : mezcla(p.ancho, q.ancho, t);
                float l = sqrtf(l2);
                c.pasa[o] = vuelta ? 0 : n == 0 && t <= 0 ? -(x * dx + z * dz) / l : n + 1 == tramos && t >= 1 ? (x * dx + z * dz) / l - l : 0;
            }
    }
    if (s.tipo != S_ZONA && !(risco && vuelta))
        return true;
    std::fill(c.lado.begin(), c.lado.end(), -1.0f);
    std::vector<float> cruces;                  // adentro: por renglones, entre cruce y cruce
    for (int a = c.a0; a <= c.a1; a++) {
        float x = r.x0 + a * r.paso;
        cruces.clear();
        for (size_t i = 0; i + 1 < m.size(); i++)
            if ((m[i].x > x) != (m[i + 1].x > x))
                cruces.push_back(m[i].z + (x - m[i].x) / (m[i + 1].x - m[i].x) * (m[i + 1].z - m[i].z));
        std::sort(cruces.begin(), cruces.end());
        for (int b = c.b0; b <= c.b1; b++) {
            float z = r.z0 + b * r.paso;
            if ((std::upper_bound(cruces.begin(), cruces.end(), z) - cruces.begin()) & 1)
                (risco ? c.lado : c.e)[(size_t)(a - c.a0) * w + b - c.b0] *= -1;
        }
    }
    return true;
}

static float hondura(const Spline &s, const std::vector<Muestra> &m)      // medio ancho, el más angosto
{
    float w = 1e9f;
    for (auto &v : m) w = fminf(w, spline_medio(s, v.ancho));
    return w;
}

void spline_alturas(const Spline &s, const std::vector<Muestra> &m, const Rejilla &r, const std::vector<float> &h0,
                    std::vector<float> &d, int a0, int a1, int b0, int b1)
{
    const float firme = r.paso * 0.7f, orilla = fmaxf(s.orilla, 0.5f);      // firme: que todo el ancho pise plano
    Campo c;
    if (s.tipo == S_RISCO) {
        const float w = pared(s, r.paso);
        if (!medir(s, m, r, w + s.fondo, a0, a1, b0, b1, c))
            return;
        for (int a = c.a0; a <= c.a1; a++)
            for (int b = c.b0; b <= c.b1; b++) {
                size_t o = (size_t)(a - c.a0) * (c.b1 - c.b0 + 1) + b - c.b0;
                float v = c.e[o] * c.lado[o] * (s.lado && !s.en_vuelta() ? -1 : 1);     // de aquel lado, positivo
                float k = std::clamp(v / w + 0.5f, 0.0f, 1.0f);                         // pareja: sigue la línea sin dientes
                if (!s.en_vuelta())
                    k *= (1 - suave((v - w / 2) / fmaxf(s.fondo, 0.5f))) * (1 - suave(c.pasa[o] / (2 * w)));
                d[(size_t)a * r.nz + b] += c.sube[o] * k * (s.lado && s.en_vuelta() ? -1 : 1);
            }
        return;
    }
    if (s.empareja <= 0 || !medir(s, m, r, firme + orilla, a0, a1, b0, b1, c))
        return;
    for (int a = c.a0; a <= c.a1; a++)
        for (int b = c.b0; b <= c.b1; b++) {
            size_t o = (size_t)(a - c.a0) * (c.b1 - c.b0 + 1) + b - c.b0, i = (size_t)a * r.nz + b;
            float t = std::clamp(1 - (c.e[o] - firme) / orilla, 0.0f, 1.0f);
            d[i] += (c.alto[o] - h0[i] - d[i]) * suave(t) * s.empareja;
            if (s.tipo == S_RIO && c.e[o] < 0)      // el cauce: baja desde la orilla y el fondo queda plano
                d[i] -= s.fondo * suave(-c.e[o] / fmaxf(r.paso, hondura(s, m) * 0.6f));
        }
}

void spline_pintura(const Spline &s, const std::vector<Muestra> &m, const Rejilla &r, int n, int cual,
                    std::vector<unsigned char> &p, int a0, int a1, int b0, int b1)
{
    Campo c;
    const bool risco = s.tipo == S_RISCO;
    const float cara = risco ? s.orilla / 2 + 0.3f : 0;     // de un risco solo se pinta la pared
    if (cual < 0 || cual >= n || !medir(s, m, r, cara + s.gasta + DIFUSA, a0, a1, b0, b1, c))
        return;
    const size_t np = (size_t)r.nx * r.nz;
    for (int a = c.a0; a <= c.a1; a++)
        for (int b = c.b0; b <= c.b1; b++) {
            const size_t o = (size_t)(a - c.a0) * (c.b1 - c.b0 + 1) + b - c.b0;
            float e = c.e[o] - cara;
            if (s.gasta > 0) e += s.gasta * std::clamp(ruido_suelo((r.x0 + a * r.paso) * 0.8f, (r.z0 + b * r.paso) * 0.8f) * 3.2f - 1.6f, -1.0f, 1.0f);
            float w = std::clamp(0.5f - e / DIFUSA, 0.0f, 1.0f);
            if (risco) w *= suave(c.sube[o] - 0.2f) * (1 - suave(c.pasa[o]));
            if (w <= 0)
                continue;
            int suma = 0;
            unsigned char *v = &p[(size_t)a * r.nz + b];
            for (int k = 0; k < n; k++)
                if (k != cual) suma += v[k * np] = (unsigned char)(v[k * np] * (1 - w));
            v[cual * np] = (unsigned char)std::min<float>(mezcla(v[cual * np], 255, w) + 0.5f, 255 - std::min(suma, 255));
        }
}

std::string splines_a_texto(const std::vector<Spline> &v)
{
    std::string t;
    char b[256];
    for (auto &s : v) {
        snprintf(b, sizeof(b), "curva4 %d %d %d %d %.4f %.4f %.4f %.4f %.4f %d %d %d %.4f %.4f %d %s\n", s.tipo, s.recta, s.cerrada, s.fija, s.empareja, s.orilla,
                 s.nivel, s.fondo, s.gasta, s.lado, s.baja, s.agua, s.agua_baja, s.corriente, (int)s.pts.size(), s.pintura.c_str());
        t += b;
        for (auto &p : s.pts) {
            snprintf(b, sizeof(b), "%.4f %.4f %.4f %.4f %d\n", p.x, p.z, p.alto, p.ancho, p.fija);
            t += b;
        }
    }
    return t;
}

std::vector<Spline> splines_de_texto(const std::string &t)
{
    std::vector<Spline> v;
    std::istringstream f(t);
    std::string l;
    while (std::getline(f, l)) {
        Spline s;
        int r, c, a, n, usado = 0, lado = 0, baja = 1, agua = 1;
        if (sscanf(l.c_str(), "curva4 %d %d %d %d %f %f %f %f %f %d %d %d %f %f %d %n", &s.tipo, &r, &c, &a, &s.empareja, &s.orilla, &s.nivel,
                   &s.fondo, &s.gasta, &lado, &baja, &agua, &s.agua_baja, &s.corriente, &n, &usado) != 15 &&
            sscanf(l.c_str(), "curva3 %d %d %d %d %f %f %f %f %f %d %d %d %n", &s.tipo, &r, &c, &a, &s.empareja, &s.orilla, &s.nivel,
                   &s.fondo, &s.gasta, &lado, &baja, &n, &usado) != 12 &&
            sscanf(l.c_str(), "curva2 %d %d %d %d %f %f %f %f %d %d %d %n", &s.tipo, &r, &c, &a, &s.empareja, &s.orilla, &s.nivel,
                   &s.fondo, &lado, &baja, &n, &usado) != 11 &&      // «curva»: los primeros, sin riscos ni ríos
            sscanf(l.c_str(), "curva %d %d %d %d %f %f %f %d %n", &s.tipo, &r, &c, &a, &s.empareja, &s.orilla, &s.nivel, &n, &usado) != 8)
            continue;
        s.recta = r; s.cerrada = c; s.fija = a; s.lado = lado; s.baja = baja; s.agua = agua;
        s.pintura = usado ? l.substr(std::min((size_t)usado, l.size())) : "";
        for (int i = 0; i < n && std::getline(f, l); i++) {
            PuntoSpline p;
            int fija = 0;
            if (sscanf(l.c_str(), "%f %f %f %f %d", &p.x, &p.z, &p.alto, &p.ancho, &fija) == 5) {
                p.fija = fija;
                s.pts.push_back(p);
            }
        }
        v.push_back(s);
    }
    return v;
}
