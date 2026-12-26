// Herramienta «Terreno»: el pincel sobre la vista, su ventana, deshacer y guardar.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "imgui.h"
#include "terreno.h"


Pincel pin;
static bool trazo = false;                      // con el botón apretado
static float objetivo = 0, circulo[3];
static bool ver_circulo = false, no_se_pudo = false;

// Donde el rayo del ratón toca el suelo (o el plano y = 0 si no hay relieve).
bool terreno_tocar(float mx, float my, float p[3])
{
    float o[3], d[3];
    vista_rayo(mx, my, o, d);
    ed.juego.escena = &ed.escena;
    auto encima = [&](float t) {
        Piso q;
        return !juego_piso(&ed.juego, o[0] + d[0] * t, o[2] + d[2] * t, 1e9f, &q) || o[1] + d[1] * t > q.y;
    };
    for (float t = 0.5f; t < 250; t += 0.5f) {
        if (encima(t))
            continue;
        float a = t - 0.5f, b = t;
        for (int i = 0; i < 10; i++) {
            float m = (a + b) * 0.5f;
            (encima(m) ? a : b) = m;
        }
        for (int i = 0; i < 3; i++) p[i] = o[i] + d[i] * b;
        return true;
    }
    if (d[1] > -1e-4f || terreno_entidad())
        return false;
    for (int i = 0; i < 3; i++) p[i] = o[i] - d[i] * o[1] / d[1];
    return true;
}

static void anotar(Terreno::Paso q)
{
    terr.atras.push_back(std::move(q));
    if (terr.atras.size() > 30)
        terr.atras.erase(terr.atras.begin());
    terr.adelante.clear();
}

void terreno_paso(bool es_pintura)
{
    Terreno::Paso q;
    if (es_pintura) q.p = terr.p; else q.d = terr.d;
    anotar(std::move(q));
}

void terreno_paso_curvas(const std::vector<Spline> &antes)
{
    Terreno::Paso q;
    q.es_curva = true;
    q.curvas = antes;
    anotar(std::move(q));
}

void terreno_paso_adornos()
{
    Terreno::Paso q;
    q.matas = adornos_texto();
    anotar(std::move(q));
}

// Los objetos suben y bajan lo mismo que el suelo que pisan.
static void mover_cosas(const std::vector<float> &antes)
{
    Entidad *suelo = terreno_entidad();
    for (int i = 0; i < ed.escena.n; i++) {
        Entidad *e = &ed.escena.ent[i];
        if (e == suelo || (e->mod && e->mod->agua))
            continue;
        e->pos[1] += terr.en(terr.df, e->pos[0] - suelo->pos[0], e->pos[2] - suelo->pos[2]) -
                     terr.en(antes, e->pos[0] - suelo->pos[0], e->pos[2] - suelo->pos[2]);
    }
}

void terreno_modo(int modo) { pin.modo = modo; }

void terreno_recalcular(const Caja &c)
{
    if (c.vacia())
        return;
    auto en = [](float v, float cero, float paso, int tope) { return (int)std::clamp((v - cero) / paso, 0.0f, (float)tope); };
    std::vector<float> antes = terr.df;
    terr.alturas(en(c.ax, terr.x0, terr.paso, terr.nx - 1), en(c.bx, terr.x0, terr.paso, terr.nx - 2) + 1,
                 en(c.az, terr.z0, terr.paso, terr.nz - 1), en(c.bz, terr.z0, terr.paso, terr.nz - 2) + 1);
    terr.componer(c.ax, c.az, c.bx, c.bz);
    if (pin.mover_cosas)
        mover_cosas(antes);
    terr.sucio = true;
    marcar_cambio();
}

void terreno_toque(const Pincel &c, float x, float z, float dt, float meta)
{
    terr.sucio = true;
    marcar_cambio();
    auto peso = [&](float dx, float dz) {       // 1 al centro, 0 en la orilla
        float r = sqrtf(dx * dx + dz * dz) / c.radio;
        return r >= 1 ? 0.0f : (1 - r * r) * (1 - r * r);
    };
    if (c.modo == T_PINTAR) {
        const float q = terr.qpaso;
        int a0 = std::max(0, (int)((x - c.radio - terr.x0) / q)), a1 = std::min(terr.px - 1, (int)((x + c.radio - terr.x0) / q) + 1);
        int b0 = std::max(0, (int)((z - c.radio - terr.z0) / q)), b1 = std::min(terr.pz - 1, (int)((z + c.radio - terr.z0) / q) + 1);
        int n = (int)terr.pinturas.size(), np = terr.px * terr.pz;
        const float cg = cosf(c.giro) / c.radio, sg = sinf(c.giro) / c.radio;
        for (int a = a0; a <= a1; a++)
            for (int b = b0; b <= b1; b++) {
                const float dx = terr.x0 + a * q - x, dz = terr.z0 + b * q - z;
                float w = c.forma ? forma_peso(c.forma, dx * cg + dz * sg, dz * cg - dx * sg, c.semilla) * fminf(1, c.fuerza * 1.5f) : fminf(1, peso(terr.x0 + a * q - x, terr.z0 + b * q - z) * (1 + c.fuerza * 60 * dt) * c.fuerza * 1.5f);
                if (w <= 0)
                    continue;
                int suma = 0;
                for (int k = 0; k < n; k++) {
                    unsigned char *v = &terr.p[k * np + a * terr.pz + b];
                    float ir = k == c.pintura ? 255.0f : 0.0f, nuevo = *v + (ir - *v) * w;
                    *v = (unsigned char)(ir > *v ? ceilf(nuevo) : floorf(nuevo));
                    if (k != c.pintura) suma += *v;
                }
                if (c.pintura >= 0) {           // entre todas no pasan del 100 %
                    unsigned char *v = &terr.p[c.pintura * np + a * terr.pz + b];
                    *v = (unsigned char)std::min<int>(*v, 255 - std::min(suma, 255));
                }
            }
        terr.componer(x - c.radio - q, z - c.radio - q, x + c.radio + q, z + c.radio + q);
        return;
    }
    std::vector<float> antes = terr.d, vista = terr.df;
    int a0 = std::max(0, (int)((x - c.radio - terr.x0) / terr.paso)), a1 = std::min(terr.nx - 1, (int)((x + c.radio - terr.x0) / terr.paso) + 1);
    int b0 = std::max(0, (int)((z - c.radio - terr.z0) / terr.paso)), b1 = std::min(terr.nz - 1, (int)((z + c.radio - terr.z0) / terr.paso) + 1);
    for (int a = a0; a <= a1; a++)
        for (int b = b0; b <= b1; b++) {
            float w = peso(terr.x0 + a * terr.paso - x, terr.z0 + b * terr.paso - z);
            if (w <= 0)
                continue;
            float &d = terr.d[a * terr.nz + b], h = terr.h0[a * terr.nz + b] + antes[a * terr.nz + b];
            float ir = fminf(1, w * c.fuerza * 12 * dt);
            if (c.modo == T_SUBIR) d += w * c.fuerza * 8 * dt;
            if (c.modo == T_BAJAR) d -= w * c.fuerza * 8 * dt;
            if (c.modo == T_APLANAR) d += (meta - h) * ir;
            if (c.modo == T_RESTAURAR) d = fabsf(d) < 0.005f ? 0 : d * (1 - ir);
            if (c.modo == T_ALISAR) {
                float s = 0;
                int n = 0;
                for (int i = std::max(0, a - 1); i <= std::min(terr.nx - 1, a + 1); i++)
                    for (int j = std::max(0, b - 1); j <= std::min(terr.nz - 1, b + 1); j++, n++)
                        s += terr.h0[i * terr.nz + j] + antes[i * terr.nz + j];
                d += (s / n - h) * ir;
            }
        }
    // una curva que pasa por aquí sigue al suelo: cambia entera
    Caja toque = {x - c.radio, z - c.radio, x + c.radio, z + c.radio};
    auto suelo = [](float u, float v) { return terr.natural(u, v); };
    for (auto &s : terr.curvas) {
        Caja j = spline_caja(s, spline_muestras(s, suelo), terr.paso);
        if (!s.lista() || !j.toca(toque))
            continue;
        a0 = std::min(a0, std::max(0, (int)((j.ax - terr.x0) / terr.paso))); a1 = std::max(a1, std::min(terr.nx - 1, (int)((j.bx - terr.x0) / terr.paso) + 1));
        b0 = std::min(b0, std::max(0, (int)((j.az - terr.z0) / terr.paso))); b1 = std::max(b1, std::min(terr.nz - 1, (int)((j.bz - terr.z0) / terr.paso) + 1));
    }
    terr.alturas(a0, a1, b0, b1);
    if (c.mover_cosas)
        mover_cosas(vista);
}

bool terreno_deshacer(bool rehacer)
{
    auto &de = rehacer ? terr.adelante : terr.atras, &a = rehacer ? terr.atras : terr.adelante;
    if (ed.herramienta != 3 || terr.modelo.empty() || ed.jugando || trazo || curvas_arrastrando())
        return false;
    if (de.empty())
        return true;                            // con el pincel en la mano no se deshace la escena
    Terreno::Paso q = std::move(de.back()), otro;
    de.pop_back();
    std::vector<float> vista = terr.df;
    if (!q.matas.empty()) {                     // adornos: el suelo no cambia
        otro.matas = adornos_texto();
        adornos_poner_texto(q.matas);
        a.push_back(std::move(otro));
        log_ed("adornos: %s (%d más)", rehacer ? "rehacer" : "deshacer", (int)de.size());
        return true;
    }
    if (q.es_curva) {
        otro.es_curva = true;
        otro.curvas = std::move(terr.curvas);
        terr.curvas = std::move(q.curvas);
    } else if (!q.p.empty()) {
        otro.p = std::move(terr.p);
        terr.p = std::move(q.p);
    } else {
        otro.d = terr.d;
        terr.d = std::move(q.d);
    }
    a.push_back(std::move(otro));
    terr.todo();
    if (pin.mover_cosas)
        mover_cosas(vista);
    terr.sucio = true;
    marcar_cambio();
    log_ed("terreno: %s (%d más)", rehacer ? "rehacer" : "deshacer", (int)de.size());
    return true;
}

void terreno_guardar()
{
    if (terr.modelo.empty() || !terr.sucio)
        return;
    terr.sucio = !terreno_escribir();
    log_ed(terr.sucio ? "ERROR: no pude guardar el terreno %s" : "terreno guardado: %s.esculpido", terr.modelo.c_str());
}

// Antes de abrir otra escena: lo que no se guardó no se queda en el modelo cargado.
void terreno_cerrar()
{
    if (!terr.modelo.empty() && terr.sucio) {
        for (int i = 0; i < ed.escena.n; i++)
            if (terr.modelo == ed.escena.ent[i].modelo)
                ed.escena.ent[i].mod = nullptr;
        recursos_olvidar(terr.modelo.c_str());
    }
    terr = Terreno();
    curvas_soltar();
    trazo = no_se_pudo = false;
}

// Cada cuadro: abre el terreno al elegir la herramienta y lo sigue si se reimportó o si volvió la escena.
void terreno_cuadro()
{
    if (ed.jugando)
        return;
    Entidad *e = terreno_entidad();
    if (!terr.modelo.empty()) {
        if (!e || terr.modelo != e->modelo) {
            terreno_cerrar();
        } else if (e->mod != terr.mod) {        // el modelo recién importado: encima va lo de ahora
            terr.mod = e->mod;
            terr.todo();
        }
    }
    if (ed.herramienta == 3 && terr.modelo.empty() && e && !no_se_pudo) {
        no_se_pudo = !terreno_abrir();
        if (!no_se_pudo)
            for (size_t i = 0; i < terr.pinturas.size(); i++)
                if (terr.pinturas[i].nombre == "camino") pin.pintura = (int)i;
    }
}

// El ratón sobre la vista. encima: está sobre la imagen y libre.
void terreno_raton(bool encima)
{
    ImGuiIO &io = ImGui::GetIO();
    ver_circulo = false;
    if (terr.modelo.empty() || ed.jugando) {
        trazo = false;
        curvas_soltar();
        return;
    }
    if (pin.modo == T_SPLINE) {
        trazo = false;
        curvas_raton(encima);
        return;
    }
    if (encima && !io.WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) pin.radio = fmaxf(1, pin.radio * 0.85f);
        if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) pin.radio = fminf(30, pin.radio * 1.18f);
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        trazo = false;
    float q[3];
    if ((!encima && !trazo) || !terreno_tocar(io.MousePos.x, io.MousePos.y, q))
        return;
    memcpy(circulo, q, sizeof(q));
    ver_circulo = true;
    Entidad *e = terreno_entidad();
    float x = q[0] - e->pos[0], z = q[2] - e->pos[2];
    if (encima && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        trazo = true;
        objetivo = terr.en(terr.h0, x, z) + terr.en(terr.df, x, z);
        if (pin.modo == T_ADORNOS) terreno_paso_adornos();
        else terreno_paso(pin.modo == T_PINTAR);
    }
    if (!trazo)
        return;
    if (pin.modo == T_ADORNOS) {
        adornos_toque(q[0], q[2], pin.radio, fminf(io.DeltaTime, 0.05f), io.KeyShift);
        return;
    }
    Pincel c = pin;
    if (c.modo == T_PINTAR && c.forma && !forma_estampar(c, x, z, ImGui::IsMouseClicked(ImGuiMouseButton_Left)))
        return;
    if (io.KeyShift && c.modo <= T_BAJAR) c.modo = T_BAJAR - c.modo;       // Mayús: al revés
    if (io.KeyShift && c.modo == T_PINTAR) c.pintura = -1;
    if (c.modo != T_PINTAR) c.radio = fmaxf(c.radio, terr.paso);           // más chico no toca ningún punto
    terreno_toque(c, x, z, fminf(io.DeltaTime, 0.05f), objetivo);
}

void terreno_dibujar()
{
    if (ed.herramienta == 3 && !ed.jugando && !terr.modelo.empty() && pin.modo == T_SPLINE)
        curvas_dibujar();
    if (!ver_circulo || ed.herramienta != 3 || ed.jugando)
        return;
    const int N = 48;
    Mat4 id = m4_identidad();
    rend_modelo(&id);
    rend_textura(nullptr);
    Vert *v = (Vert *)rend_temp(N * 4 * sizeof(Vert));
    unsigned c = pin.modo == T_PINTAR ? rgba(0.1f, 0.35f, 0.5f, 1) : rgba(0.5f, 0.45f, 0.1f, 1);
    for (int k = 0; k < 2; k++)                 // la orilla y la mitad de fuerza
        for (int i = 0; i < N * 2; i++) {
            float t = ((i + 1) / 2) * 2 * PI_F / N, r = pin.radio * (k ? 0.54f : 1);
            float x = circulo[0] + sinf(t) * r, z = circulo[2] + cosf(t) * r;
            Piso q;
            float y = juego_piso(&ed.juego, x, z, 1e9f, &q) ? q.y : circulo[1];
            v[k * N * 2 + i] = {0, 0, c, x, y + 0.08f, z};
        }
    rend_triangulos(v, N * 4, nullptr, N * 4, R_LINEAS | R_SIN_NIEBLA | R_AMBAS_CARAS);
}

