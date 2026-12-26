// El agua de los ríos del terreno: de cada spline Río saca los cortes que dibuja el juego (nucleo/agua.h).
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "terreno.h"

extern "C" {
#include "../nucleo/agua.h"
}

static const int CADA = 3;                      // muestras de medio metro entre corte y corte
static const float SOBRA = 0.9f;                // se mete bajo la orilla, y ahí la tapa el suelo
static bool sucia = false;

static short cm(float m) { return (short)std::clamp(lroundf(m * 100), -32000L, 32000L); }

static void un_rio(const Spline &s, const Entidad *e)
{
    std::vector<Muestra> m = spline_muestras(s, [](float x, float z) { return terr.natural(x, z); });
    const int n = (int)m.size();
    if (n < 2 || !agua_rio(s.corriente))
        return;
    if (m[n - 1].alto > m[0].alto + 0.05f)      // corre hacia lo bajo
        std::reverse(m.begin(), m.end());
    float antes[2][2] = {{0}};
    auto corte = [&](float x, float z, float alto, float tx, float tz, float r, bool primero) {      // (tx, tz): río abajo
        float o[2][2];                          // las dos orillas
        for (int k = 0; k < 2; k++) {
            const float w = k ? r : -r;
            o[k][0] = x - tz * w;
            o[k][1] = z + tx * w;
            // en una vuelta cerrada la orilla de adentro se regresaría y se encimaría: ahí se queda quieta
            if (!primero && (o[k][0] - antes[k][0]) * tx + (o[k][1] - antes[k][1]) * tz < 0) { o[k][0] = antes[k][0]; o[k][1] = antes[k][1]; }
            antes[k][0] = o[k][0];
            antes[k][1] = o[k][1];
        }
        const float cx = (o[0][0] + o[1][0]) / 2, cz = (o[0][1] + o[1][1]) / 2, mx = (o[1][0] - o[0][0]) / 2, mz = (o[1][1] - o[0][1]) / 2;
        const float y = alto - s.agua_baja;
        CorteAgua c = {cm(cx + e->pos[0]), cm(cz + e->pos[2]), cm(y + e->pos[1]), cm(mx), cm(mz), {0}};
        for (int k = 0; k < AGUA_PUNTOS; k++) {
            const float px = cx + mx * agua_lado[k], pz = cz + mz * agua_lado[k];
            c.hondo[k] = cm(y - terr.en(terr.h0, px, pz) - terr.en(terr.df, px, pz));
        }
        agua_corte(c);
    };
    static const float PUNTA[] = {0.98f, 0.85f, 0.6f, 0.3f};     // el cauce acaba redondo: el agua también
    const bool vuelta = s.en_vuelta();
    for (int i = 0; ; i = std::min(i + CADA, n - 1)) {
        const Muestra &a = m[std::max(i - 1, 0)], &b = m[std::min(i + 1, n - 1)], &p = m[i];
        const float l = fmaxf(hypotf(b.x - a.x, b.z - a.z), 1e-4f), tx = (b.x - a.x) / l, tz = (b.z - a.z) / l, r = p.ancho / 2 + SOBRA;
        if (!i && !vuelta)
            for (int k = 0; k < 4; k++) corte(p.x - tx * r * PUNTA[k], p.z - tz * r * PUNTA[k], p.alto, tx, tz, r * sqrtf(1 - PUNTA[k] * PUNTA[k]), true);
        corte(p.x, p.z, p.alto, tx, tz, r, !i);
        if (i < n - 1)
            continue;
        for (int k = 3; k >= 0 && !vuelta; k--) corte(p.x + tx * r * PUNTA[k], p.z + tz * r * PUNTA[k], p.alto, tx, tz, r * sqrtf(1 - PUNTA[k] * PUNTA[k]), true);
        break;
    }
}

void agua_de_curvas()
{
    const Entidad *e = terreno_entidad();
    if (!e)
        return;
    agua_vaciar();
    for (auto &s : terr.curvas)
        if (s.tipo == S_RIO && s.agua && s.lista())
            un_rio(s, e);
    sucia = true;
}

std::string agua_texto()
{
    char *t = agua_a_texto();
    std::string s = t ? t : "";
    free(t);
    return s;
}

void agua_poner_texto(const std::string &t) { agua_de_texto(t.c_str()); }

void agua_cargar(const std::string &escena)
{
    agua_abrir(escena.c_str());
    sucia = false;
}

void agua_escribir()
{
    if (!sucia)
        return;
    const int n = agua_guardar(ed.escena_ruta.c_str());
    sucia = n < 0;
    log_ed(n < 0 ? "ERROR: no pude guardar el agua" : "ríos con agua guardados: %d", n);
}

bool agua_ventana(Spline &s)
{
    bool cambio = ImGui::Checkbox("Con agua", &s.agua);
    if (!s.agua)
        return cambio;
    cambio |= ImGui::SliderFloat("Agua bajo la orilla", &s.agua_baja, 0.05f, fmaxf(0.1f, s.fondo - 0.1f), "%.2f m");
    cambio |= ImGui::SliderFloat("Corriente", &s.corriente, 0, 4, "%.1f m/s");
    ImGui::TextColored(ImVec4(0.95f, 0.8f, 0.4f, 1), s.fondo - s.agua_baja >= 0.9f ? "Honda: no se puede cruzar" : "Bajita: se cruza caminando");
    return cambio;
}
