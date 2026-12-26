// Datos del editor de terrenos: abre un suelo, guarda lo esculpido y lo pasa al modelo en vivo.
// Las cuentas son las mismas que hace herramientas/esculpido.py al importar.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "terreno.h"

extern "C" {
#include "../plataforma/pc/rend_pc.h"
}

namespace fs = std::filesystem;

#ifndef MOTOR_DIR
#define MOTOR_DIR "."
#endif

Terreno terr;
static const float PIXELES_POR_METRO = 8.192f;

std::string terreno_archivo(const std::string &modelo, const char *ext)
{
    return ed.proyecto + "/assets/suelos/" + modelo + ext;
}

Entidad *terreno_entidad()
{
    for (int i = 0; i < ed.escena.n; i++) {
        Entidad *e = &ed.escena.ent[i];
        if (e->mod && entidad_comp(e, "Suelo") && fs::exists(terreno_archivo(e->modelo, ".gltf")))
            return e;
    }
    return nullptr;
}

template <class T>
static float entre(const T *m, int nx, int nz, float i, float j)
{
    i = fminf(fmaxf(i, 0), nx - 1.0001f);
    j = fminf(fmaxf(j, 0), nz - 1.0001f);
    int a = (int)i, b = (int)j;
    float u = i - a, v = j - b;
    const T *q = m + a * nz + b;
    return q[0] * (1 - u) * (1 - v) + q[nz] * u * (1 - v) + q[1] * (1 - u) * v + q[nz + 1] * u * v;
}

float Terreno::en(const std::vector<float> &m, float x, float z) const
{
    return entre(m.data(), nx, nz, (x - x0) / paso, (z - z0) / paso);
}

static void pendiente(const Terreno &t, int a, int b, float &gx, float &gz)
{
    const float *q = &t.df[a * t.nz + b];
    gx = a > 0 && a < t.nx - 1 ? (q[t.nz] - q[-t.nz]) / (2 * t.paso) : 0;
    gz = b > 0 && b < t.nz - 1 ? (q[1] - q[-1]) / (2 * t.paso) : 0;
}

static bool es_suelo(const MallaMod *s) { return !strcmp(s->nombre, "suelo") || !strcmp(s->nombre, "grano"); }

void Terreno::alturas(int a0, int a1, int b0, int b1)
{
    for (int a = a0; a <= a1; a++)
        std::copy(&d[a * nz + b0], &d[a * nz + b1] + 1, &df[a * nz + b0]);
    auto suelo = [this](float x, float z) { return natural(x, z); };
    for (auto &s : curvas)
        spline_alturas(s, spline_muestras(s, suelo), rejilla(), h0, df, a0, a1, b0, b1);
    if (const Entidad *e = terreno_entidad())  // lo pintado encima se vuelve a apoyar
        matas_rehacer_en(x0 + (a0 - 1) * paso + e->pos[0], z0 + (b0 - 1) * paso + e->pos[2], x0 + (a1 + 1) * paso + e->pos[0], z0 + (b1 + 1) * paso + e->pos[2]);
    agua_de_curvas();
    a0 = std::max(a0 - 1, 0); a1 = std::min(a1 + 1, nx - 1);     // la orilla cambia de pendiente
    b0 = std::max(b0 - 1, 0); b1 = std::min(b1 + 1, nz - 1);
    float ax = x0 + (a0 - 0.5f) * paso, bx = x0 + (a1 + 0.5f) * paso;
    float az = z0 + (b0 - 0.5f) * paso, bz = z0 + (b1 + 0.5f) * paso;
    for (int k = 0; k < mod->nmallas; k++) {
        MallaMod *s = &mod->malla[k];
        if (!es_suelo(s) || s->max[0] < ax || s->min[0] > bx || s->max[2] < az || s->min[2] > bz)
            continue;
        s->min[1] = 1e9f;
        s->max[1] = -1e9f;
        for (int i = 0; i < s->nv; i++) {
            VertMod *v = &s->v[i];
            int a = (int)lroundf((v->p[0] - x0) / paso), b = (int)lroundf((v->p[2] - z0) / paso);
            if (a >= a0 && a <= a1 && b >= b0 && b <= b1) {
                float gx, gz;
                pendiente(*this, a, b, gx, gz);
                v->p[1] = alto(a, b);
                float n[3] = {-(gx0[a * nz + b] + gx), 1, -(gz0[a * nz + b] + gz)};
                float l = sqrtf(n[0] * n[0] + 1 + n[2] * n[2]);
                for (int e = 0; e < 3; e++) v->n[e] = n[e] / l;
            }
            s->min[1] = fminf(s->min[1], v->p[1]);
            s->max[1] = fmaxf(s->max[1], v->p[1]);
        }
        free(s->hecho);                        // se vuelve a armar al dibujar
        s->hecho = nullptr;
        mod->min[1] = fminf(mod->min[1], s->min[1]);
        mod->max[1] = fmaxf(mod->max[1], s->max[1]);
    }
}

void Terreno::componer(float ax, float az, float bx, float bz)
{
    const int n = (int)pinturas.size(), np = px * pz;
    std::vector<unsigned char> sale;
    auto en = [&](float v, float cero, int tope) { return (int)std::clamp((v - cero) / qpaso, 0.0f, (float)tope); };
    const int a0 = en(ax, x0, px - 1), a1 = en(bx, x0, px - 2) + 1, b0 = en(az, z0, pz - 1), b1 = en(bz, z0, pz - 2) + 1;
    for (int k = 0; k < n; k++)
        for (int a = a0; a <= a1; a++) {
            size_t i = (size_t)k * np + a * pz;
            std::copy(&p[i + b0], &p[i + b1] + 1, &pf[i + b0]);
        }
    auto suelo = [this](float x, float z) { return natural(x, z); };
    for (auto &s : curvas)
        for (int k = 0; k < n; k++)
            if (pinturas[k].nombre == s.pintura)
                spline_pintura(s, spline_muestras(s, suelo), {px, pz, x0, z0, qpaso}, n, k, pf, a0, a1, b0, b1);
    for (size_t c = 0; c < cuadros.size() && c < (size_t)mod->ntex; c++) {
        const Imagen &q = cuadros[c];
        float ex = (q.x1 - q.x0) / q.w, ez = (q.z1 - q.z0) / q.h;
        int i0 = (int)fmaxf(0, floorf((ax - q.x0) / ex)), i1 = (int)fminf(q.w, ceilf((bx - q.x0) / ex));
        int j0 = (int)fmaxf(0, floorf((az - q.z0) / ez)), j1 = (int)fminf(q.h, ceilf((bz - q.z0) / ez));
        if (i0 >= i1 || j0 >= j1)
            continue;
        sale.resize((i1 - i0) * (j1 - j0) * 4);
        unsigned char *o = sale.data();
        for (int j = j0; j < j1; j++)
            for (int i = i0; i < i1; i++, o += 4) {
                float x = q.x0 + (i + 0.5f) * ex, z = q.z0 + (j + 0.5f) * ez, suma[3] = {0, 0, 0}, resto = 1, total = 0;
                for (int k = 0; k < n; k++) {
                    float m = entre(&pf[k * np], px, pz, (x - x0) / qpaso, (z - z0) / qpaso) / 255;
                    if (m <= 0)
                        continue;
                    const Imagen &t = pinturas[k];
                    int u = (int)floorf(x * PIXELES_POR_METRO) % t.w, v = (int)floorf(z * PIXELES_POR_METRO) % t.h;
                    const unsigned char *c4 = &t.px[((v < 0 ? v + t.h : v) * t.w + (u < 0 ? u + t.w : u)) * 4];
                    float f = m * m * m * m;                   // a la cuarta: gana una y la orilla sale nítida
                    for (int e = 0; e < 3; e++) suma[e] += c4[e] * f;
                    total += f;
                    resto -= m;
                }
                resto = fmaxf(resto, 0);
                resto *= resto * resto * resto;
                total += resto;
                const unsigned char *b = &q.px[(j * q.w + i) * 4];
                for (int e = 0; e < 3; e++)
                    o[e] = (unsigned char)fminf(255, (b[e] * resto + suma[e]) / total + 0.5f);
                o[3] = 255;
            }
        rend_pc_textura_parte(mod->tex[c], i0, j0, i1 - i0, j1 - j0, sale.data());
    }
}

template <class T>
static T saca(const std::vector<char> &b, size_t &k)
{
    T v{};
    if (k + sizeof(T) <= b.size())
        memcpy(&v, &b[k], sizeof(T));
    k += sizeof(T);
    return v;
}

static std::vector<char> archivo(const std::string &r)
{
    std::ifstream f(r, std::ios::binary);
    return std::vector<char>((std::istreambuf_iterator<char>(f)), {});
}

// Texturas sin pintar y pinturas, por medio de terreno_abrir.py (el editor no lee PNG).
static bool traer_imagenes(Terreno &t)
{
    std::string raw = ed.proyecto + "/importado/.terreno.raw";
    std::string cmd = "python3 -I '" MOTOR_DIR "/herramientas/terreno_abrir.py' '" + terreno_archivo(t.modelo, ".gltf") +
                      "' '" + raw + "' 2>&1";
    FILE *f = popen(cmd.c_str(), "r");
    std::string dijo;
    char linea[256];
    while (f && fgets(linea, sizeof(linea), f)) dijo += linea;
    if (!f || pclose(f) != 0) {
        log_ed("ERROR al abrir el terreno: %s", dijo.c_str());
        return false;
    }
    std::vector<char> b = archivo(raw);
    fs::remove(raw);
    size_t k = 0;
    for (int vuelta = 0; vuelta < 3; vuelta++)     // pinturas, texturas del suelo, formas del pincel
        for (int n = saca<int>(b, k); n > 0; n--) {
            Terreno::Imagen im;
            if (vuelta != 1) {
                im.nombre = std::string(&b[k], strnlen(&b[k], 16));
                k += 16;
            }
            im.w = saca<int>(b, k); im.h = saca<int>(b, k);
            if (vuelta == 1) {
                im.x0 = saca<float>(b, k); im.x1 = saca<float>(b, k);
                im.z0 = saca<float>(b, k); im.z1 = saca<float>(b, k);
            }
            size_t bytes = (size_t)im.w * im.h * 4;
            if (k + bytes > b.size())
                return false;
            im.px.assign(b.begin() + k, b.begin() + k + bytes);
            k += bytes;
            (vuelta == 1 ? t.cuadros : vuelta ? t.pinceles : t.pinturas).push_back(std::move(im));
        }
    return !t.cuadros.empty();
}

// Lo que trae un .esculpido, acomodado a la cuadrícula de t si es otra.
static bool desarmar(const Terreno &t, const std::vector<char> &b, std::vector<float> &sd, std::vector<unsigned char> &sp)
{
    if (b.size() < 48 || memcmp(b.data(), "TER1", 4) != 0)
        return false;
    size_t k = 4;
    int nx = saca<int>(b, k), nz = saca<int>(b, k);
    float x0 = saca<float>(b, k), z0 = saca<float>(b, k), paso = saca<float>(b, k);
    int px = saca<int>(b, k), pz = saca<int>(b, k);
    float qx = saca<float>(b, k), qz = saca<float>(b, k), qp = saca<float>(b, k);
    int n = saca<int>(b, k);
    size_t nom = k, alt = k + 16 * n, pin = alt + (size_t)nx * nz * 4;
    if (nx < 2 || nz < 2 || px < 2 || pz < 2 || b.size() < pin + (size_t)n * px * pz)
        return false;
    std::vector<float> d(nx * nz);
    memcpy(d.data(), &b[alt], d.size() * 4);
    for (int a = 0; a < t.nx; a++)
        for (int c = 0; c < t.nz; c++)
            sd[a * t.nz + c] = entre(d.data(), nx, nz, (t.x0 + a * t.paso - x0) / paso, (t.z0 + c * t.paso - z0) / paso);
    for (int i = 0; i < n; i++) {
        std::string nombre(&b[nom + 16 * i], strnlen(&b[nom + 16 * i], 16));
        const unsigned char *capa = (const unsigned char *)&b[pin + (size_t)i * px * pz];
        size_t cual = 0;
        while (cual < t.pinturas.size() && t.pinturas[cual].nombre != nombre) cual++;
        if (cual == t.pinturas.size()) {
            if (std::any_of(capa, capa + px * pz, [](unsigned char v) { return v != 0; }))
                log_ed("AVISO: falta la pintura %s.png; si guardas, se pierde lo pintado con ella", nombre.c_str());
            continue;
        }
        for (int a = 0; a < t.px; a++)
            for (int c = 0; c < t.pz; c++)
                sp[(cual * t.px + a) * t.pz + c] = (unsigned char)(0.5f +
                    entre(capa, px, pz, (t.x0 + a * t.qpaso - qx) / qp, (t.z0 + c * t.qpaso - qz) / qp));
    }
    return true;
}

static unsigned huella(const std::vector<char> &b)
{
    unsigned h = 2166136261u;
    for (char c : b) h = (h ^ (unsigned char)c) * 16777619u;
    return h;
}

// El .splines: las curvas y cómo estaba el suelo debajo. Si el .esculpido no es con el que se guardó (se restauró
// uno viejo, por ejemplo), manda el .esculpido y las curvas se le ponen encima.
static void leer_curvas(Terreno &t, const std::vector<char> &esculpido)
{
    std::vector<char> b = archivo(terreno_archivo(t.modelo, ".splines"));
    size_t k = 4;
    if (b.size() < 12 || memcmp(b.data(), "SPL1", 4) != 0)
        return;
    unsigned h = saca<unsigned>(b, k);
    size_t n = saca<unsigned>(b, k);
    if (k + n > b.size())
        return;
    t.curvas = splines_de_texto(std::string(&b[k], n));
    if (h != huella(esculpido) || !desarmar(t, std::vector<char>(b.begin() + k + n, b.end()), t.d, t.p))
        log_ed("AVISO: el terreno cambió fuera del editor; las curvas van encima de lo que hay ahora");
}

bool terreno_abrir()
{
    Entidad *e = terreno_entidad();
    terr = Terreno();
    if (!e)
        return false;
    Terreno t;
    t.modelo = e->modelo;
    t.mod = e->mod;
    float x1 = -1e9f, z1 = -1e9f;
    t.x0 = t.z0 = 1e9f;
    const MallaMod *una = nullptr;
    for (int k = 0; k < t.mod->nmallas; k++) {
        const MallaMod *s = &t.mod->malla[k];
        if (strcmp(s->nombre, "suelo"))
            continue;
        una = s;
        t.x0 = fminf(t.x0, s->min[0]); x1 = fmaxf(x1, s->max[0]);
        t.z0 = fminf(t.z0, s->min[2]); z1 = fmaxf(z1, s->max[2]);
    }
    if (!una)
        return false;
    t.paso = 1e9f;                             // la distancia más chica entre puntos vecinos
    for (int i = 1; i < una->nv; i++) {
        float dx = fabsf(una->v[i].p[0] - una->v[0].p[0]);
        if (dx > 0.01f) t.paso = fminf(t.paso, dx);
    }
    t.nx = (int)lroundf((x1 - t.x0) / t.paso) + 1;
    t.nz = (int)lroundf((z1 - t.z0) / t.paso) + 1;
    t.px = (int)((x1 - t.x0) / t.qpaso) + 2;
    t.pz = (int)((z1 - t.z0) / t.qpaso) + 2;
    if (!traer_imagenes(t))
        return false;
    t.h0.assign(t.nx * t.nz, 0); t.gx0 = t.gz0 = t.df = t.h0;
    t.pf.assign(t.pinturas.size() * t.px * t.pz, 0);
    std::vector<char> esculpido = archivo(terreno_archivo(t.modelo, ".esculpido"));
    desarmar(t, esculpido, t.df, t.pf);
    t.d = t.df;
    t.p = t.pf;
    leer_curvas(t, esculpido);
    for (int k = 0; k < t.mod->nmallas; k++) { // lo que ya trae el modelo, menos lo esculpido
        const MallaMod *s = &t.mod->malla[k];
        if (strcmp(s->nombre, "suelo"))
            continue;
        for (int i = 0; i < s->nv; i++) {
            const VertMod *v = &s->v[i];
            int a = (int)lroundf((v->p[0] - t.x0) / t.paso), b = (int)lroundf((v->p[2] - t.z0) / t.paso);
            float gx, gz;
            pendiente(t, a, b, gx, gz);
            t.h0[a * t.nz + b] = v->p[1] - t.df[a * t.nz + b];
            t.gx0[a * t.nz + b] = -v->n[0] / v->n[1] - gx;
            t.gz0[a * t.nz + b] = -v->n[2] / v->n[1] - gz;
        }
    }
    terr = std::move(t);
    if (!terr.curvas.empty())
        terr.todo();
    return true;
}

static std::vector<char> armar(const std::vector<float> &d, const std::vector<unsigned char> &p)
{
    std::vector<char> b;
    int n = (int)terr.pinturas.size();
    auto pon = [&](const void *v, size_t t) { b.insert(b.end(), (const char *)v, (const char *)v + t); };
    pon("TER1", 4);
    pon(&terr.nx, 4); pon(&terr.nz, 4); pon(&terr.x0, 4); pon(&terr.z0, 4); pon(&terr.paso, 4);
    pon(&terr.px, 4); pon(&terr.pz, 4); pon(&terr.x0, 4); pon(&terr.z0, 4); pon(&terr.qpaso, 4);
    pon(&n, 4);
    for (auto &im : terr.pinturas) {
        char nombre[16] = "";
        memcpy(nombre, im.nombre.data(), std::min<size_t>(im.nombre.size(), 15));
        pon(nombre, 16);
    }
    pon(d.data(), d.size() * 4);
    pon(p.data(), p.size());
    return b;
}

// De un golpe: nunca queda a medias.
static bool guardar(const std::string &r, const std::vector<char> &b)
{
    {
        std::ofstream f(r + ".tmp", std::ios::binary);
        f.write(b.data(), b.size());
        if (!f.good())
            return false;
    }
    std::error_code error;
    fs::rename(r + ".tmp", r, error);
    return !error;
}

// El .esculpido lleva todo junto (así lo lee el importador); el .splines, lo necesario para seguir editando.
bool terreno_escribir()
{
    std::vector<char> b = armar(terr.df, terr.pf);
    std::string r = terreno_archivo(terr.modelo, ".splines");
    if (!terr.curvas.empty()) {
        std::vector<char> s = {'S', 'P', 'L', '1'}, abajo = armar(terr.d, terr.p);
        std::string t = splines_a_texto(terr.curvas);
        unsigned v[2] = {huella(b), (unsigned)t.size()};
        s.insert(s.end(), (char *)v, (char *)v + 8);
        s.insert(s.end(), t.begin(), t.end());
        s.insert(s.end(), abajo.begin(), abajo.end());
        if (!guardar(r, s))
            return false;
    }
    if (!guardar(terreno_archivo(terr.modelo, ".esculpido"), b))
        return false;
    std::error_code error;
    if (terr.curvas.empty())
        fs::remove(r, error);
    return true;
}
