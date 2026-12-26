// Pincel de adornos: pone muchas matas de una pasada. La lista y el dibujo están en nucleo/matas.c.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "imgui.h"
#include "terreno.h"

static bool usar[MATAS_CLASES], sucio = false;
static float densidad = 1.5f, chica = 0.8f, grande = 1.2f, ladera = 35;
static bool girar = true, limpio = true;

std::string adornos_texto()
{
    char *t = matas_a_texto(1);
    std::string s = t ? t : "";
    free(t);
    return s;
}

void adornos_poner_texto(const std::string &t)
{
    matas_de_texto(t.c_str());
    sucio = true;
    marcar_cambio();
}

void adornos_abrir(const std::string &escena)
{
    matas_abrir(escena.c_str());
    std::fill(usar, usar + MATAS_CLASES, true);
    sucio = false;
}

void adornos_guardar()
{
    if (!sucio)
        return;
    int n = matas_guardar(ed.escena_ruta.c_str());
    sucio = n < 0;
    log_ed(n < 0 ? "ERROR: no pude guardar los adornos" : "adornos guardados: %d", n);
}

int adornos_agregar(const std::string &modelo, const std::string &malla)
{
    const int antes = matas.n, k = matas_clase(modelo.c_str(), malla.c_str());
    if (k < 0)
        log_ed("AVISO: ya son %d adornos distintos; quita uno", MATAS_CLASES);
    else if (matas.n > antes)
        usar[k] = true;
    return k;
}

void adornos_elegir(int solo, float por_m2)
{
    for (int k = 0; k < MATAS_CLASES; k++) usar[k] = k == solo;
    densidad = por_m2;
}

// Encima de un camino, río, roca… pintados aquí (el pasto no cuenta).
static bool pintado(float x, float z)
{
    Entidad *e = terreno_entidad();
    if (!e || terr.modelo.empty())
        return false;
    const int a = (int)lroundf((x - e->pos[0] - terr.x0) / terr.qpaso), b = (int)lroundf((z - e->pos[2] - terr.z0) / terr.qpaso);
    if (a < 0 || b < 0 || a >= terr.px || b >= terr.pz)
        return true;
    int suma = 0;
    for (size_t k = 0; k < terr.pinturas.size(); k++)
        if (terr.pinturas[k].nombre != "pasto")
            suma += terr.pf[(k * terr.px + a) * terr.pz + b];
    return suma > 80;
}

// ¿Se puede poner una aquí? Nunca dentro de objetos, agua ni paredes.
static bool cabe(float x, float z)
{
    Piso p;
    if (!juego_piso(&ed.juego, x, z, 1e9f, &p) || p.escalera || p.plana < cosf(ladera * GRAD) || p.agua > p.y + 0.02f ||
        !juego_libre(&ed.juego, nullptr, x, z, 0.25f))
        return false;
    for (int i = 0; i < ed.escena.n; i++) {
        Entidad *e = &ed.escena.ent[i];
        if (!entidad_comp(e, "Forma"))
            continue;
        const float g = -e->rot[1] * GRAD, dx = x - e->pos[0], dz = z - e->pos[2];
        if (fabsf(dx * cosf(g) + dz * sinf(g)) < e->esc[0] * 0.5f + 0.2f && fabsf(-dx * sinf(g) + dz * cosf(g)) < e->esc[2] * 0.5f + 0.2f)
            return false;
    }
    return !limpio || !pintado(x, z);
}

static float azar() { return rand() / (RAND_MAX + 1.0f); }

int adornos_toque(float x, float z, float radio, float dt, bool borrar)
{
    int cambio = 0, elegidas[MATAS_CLASES], n = 0;
    ed.juego.escena = &ed.escena;
    for (int k = 0; k < matas.n; k++)
        if (usar[k]) elegidas[n++] = k;
    if (!n)
        return 0;
    if (borrar) {
        for (int i = 0; i < n; i++) {
            ClaseMata &c = matas.c[elegidas[i]];
            Mata *fin = std::remove_if(c.m, c.m + c.n, [&](const Mata &m) { return hypotf(m.x * 0.01f - x, m.z * 0.01f - z) < radio; });
            cambio += c.n - (int)(fin - c.m);
            c.n = (int)(fin - c.m);
        }
    } else {
        std::vector<Mata> aqui;                 // las que ya hay cerca: ni se enciman ni se pasan de la densidad
        const float lejos = 0.72f / sqrtf(densidad), tope = radio + lejos;
        int dentro = 0;
        for (int i = 0; i < n; i++)
            for (int q = 0; q < matas.c[elegidas[i]].n; q++) {
                const Mata &m = matas.c[elegidas[i]].m[q];
                const float d = hypotf(m.x * 0.01f - x, m.z * 0.01f - z);
                if (d < tope) aqui.push_back(m);
                dentro += d < radio;
            }
        const float area = PI_F * radio * radio, meta = area * densidad;
        const int intentos = std::min(400, (int)(meta * dt * 14 + 1));
        for (int i = 0; i < intentos && dentro < meta; i++) {
            const float r = radio * sqrtf(azar()), g = azar() * 2 * PI_F, u = x + cosf(g) * r, v = z + sinf(g) * r;
            if (fabsf(u) > 320 || fabsf(v) > 320 ||
                std::any_of(aqui.begin(), aqui.end(), [&](const Mata &m) { return hypotf(m.x * 0.01f - u, m.z * 0.01f - v) < lejos; }) || !cabe(u, v))
                continue;
            const Mata m = {(short)lroundf(u * 100), (short)lroundf(v * 100), (short)(girar ? rand() % 360 : 0),
                            (short)lroundf((chica + (std::max(chica, grande) - chica) * azar()) * 100)};
            if (!matas_poner(elegidas[rand() % n], m))
                break;
            aqui.push_back(m);
            dentro++;
            cambio++;
        }
    }
    if (cambio) {
        matas_rehacer_en(x - radio, z - radio, x + radio, z + radio);
        sucio = true;
        marcar_cambio();
    }
    return cambio;
}

// Las que quedaron donde después se hizo un camino, un río o un objeto.
int adornos_limpiar()
{
    int quitadas = 0;
    ed.juego.escena = &ed.escena;
    for (int k = 0; k < matas.n; k++) {
        ClaseMata &c = matas.c[k];
        Mata *fin = std::remove_if(c.m, c.m + c.n, [](const Mata &m) { return !cabe(m.x * 0.01f, m.z * 0.01f); });
        quitadas += c.n - (int)(fin - c.m);
        c.n = (int)(fin - c.m);
    }
    if (quitadas) {
        matas_rehacer();
        sucio = true;
        marcar_cambio();
    }
    return quitadas;
}

static void elegir_modelo()
{
    static std::string modelo;
    if (ImGui::BeginCombo("##modelo", modelo.empty() ? "Agregar un adorno…" : modelo.c_str())) {
        for (auto &m : modelos_importados())
            if (ImGui::Selectable(m.c_str(), m == modelo)) modelo = m;
        ImGui::EndCombo();
    }
    if (ImGui::BeginDragDropTarget()) {         // o soltarlo desde Proyecto
        if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("MODELO")) modelo = (const char *)pl->Data;
        ImGui::EndDragDropTarget();
    }
    if (modelo.empty())
        return;
    const Modelo *m = recursos_modelo(modelo.c_str());
    std::string pieza;
    bool ya = false;
    if (!m) {
        ImGui::TextDisabled("No se pudo abrir.");
    } else {
        ImGui::TextDisabled("¿Qué parte?");
        char t[96];
        snprintf(t, sizeof(t), "todo (%d triángulos)", m->tris);
        ya = ImGui::Selectable(t);
        for (int i = 0; i < m->nmallas && m->nmallas > 1; i++) {
            const MallaMod *s = &m->malla[i];
            if (s->fijo < 0 || (s->flags & (MM_INVISIBLE | MM_AGUA | MM_MULTIPLICAR)))
                continue;
            snprintf(t, sizeof(t), "%s (%d)##%d", s->nombre, s->ni / 3, i);
            if (ImGui::Selectable(t)) { ya = true; pieza = s->nombre; }
        }
        if (m->nanims) ImGui::TextDisabled("Sus partes con huesos no salen: los adornos no se mueven.");
    }
    if (ya) {
        terreno_paso_adornos();
        adornos_agregar(modelo, pieza);
        modelo.clear();
    }
}

// Como los vería el jugador parado donde mira la vista: la cámara del juego, no la del editor.
static int tris_en_juego()
{
    float d = 10, inc = 48;
    for (int i = 0; i < ed.escena.n; i++)
        if (const float *c = (const float *)entidad_comp(&ed.escena.ent[i], "CamaraSeguir")) { d = c[0]; inc = c[1]; }
    const float *m = ed.cam_meta;
    Piso p;
    const float y = juego_piso(&ed.juego, m[0], m[2], 1e9f, &p) ? p.y : 0, meta[3] = {m[0], y + 0.8f, m[2]};
    const float ojo[3] = {m[0] + sinf(ed.cam_yaw) * cosf(inc * GRAD) * d, meta[1] + sinf(inc * GRAD) * d, m[2] + cosf(ed.cam_yaw) * cosf(inc * GRAD) * d};
    const Mat4 v = m4_mirar(ojo, meta), pr = m4_perspectiva(50, 480 / 272.0f, 0.3f, 200);
    return matas_contar(ojo, &v, &pr, ed.escena.niebla[1]);
}

void adornos_ventana()
{
    ImGui::SliderFloat("Tamaño", &pin.radio, 1, 30, "%.1f m", ImGuiSliderFlags_Logarithmic);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("También con las teclas [ y ]");
    ImGui::SliderFloat("Cuántos", &densidad, 0.05f, 8, "%.2f por m²", ImGuiSliderFlags_Logarithmic);
    ImGui::DragFloatRange2("Escala", &chica, &grande, 0.01f, 0.2f, 4, "%.2f", "%.2f");
    ImGui::SliderFloat("Ladera máxima", &ladera, 5, 60, "%.0f°");
    ImGui::Checkbox("Girar al azar", &girar);
    ImGui::Checkbox("No sobre caminos ni ríos pintados", &limpio);
    ImGui::SeparatorText("Adornos");
    int quitar = -1, total = 0;
    for (int k = 0; k < matas.n; k++) {
        const ClaseMata &c = matas.c[k];
        ImGui::PushID(k);
        const int t = matas_tris(k);
        const std::string n = c.malla[0] ? std::string(c.modelo) + " · " + c.malla : c.modelo;
        ImGui::Checkbox(n.c_str(), &usar[k]);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Los marcados se mezclan al pintar y al borrar");
        if (t > 40) ImGui::TextColored(ImVec4(0.95f, 0.7f, 0.35f, 1), "   %d · %d triángulos c/u: pesado para muchos", c.n, t);
        else ImGui::TextDisabled("   %d · %d triángulos c/u", c.n, t);
        ImGui::SameLine();
        if (ImGui::SmallButton("Quitar")) quitar = k;
        total += c.n;
        ImGui::PopID();
    }
    if (quitar >= 0) {
        terreno_paso_adornos();
        matas_quitar_clase(quitar);
        std::copy(usar + quitar + 1, usar + MATAS_CLASES, usar + quitar);
        sucio = true;
        marcar_cambio();
    }
    elegir_modelo();
    ImGui::SeparatorText("Lo que gastan");
    if (ImGui::SliderFloat("Se ven hasta", &matas.lejos, 8, 80, "%.0f m")) { sucio = true; marcar_cambio(); }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("En el juego. Se van perdiendo de a poco desde el 60 %% de la distancia; aquí se ven todos");
    ImGui::Text("%d en la escena, %.0f KB", total, matas_medida.bytes / 1024.0f);
    const int tris = tris_en_juego();
    const bool mucho = tris > 5000;
    ImGui::TextColored(mucho ? ImVec4(0.95f, 0.5f, 0.4f, 1) : ImVec4(0.6f, 0.85f, 0.6f, 1), "Jugando aquí: %d triángulos%s", tris, mucho ? ", mucho para la PSP" : "");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Los adornos que se verían con el personaje parado al centro de esta vista");
    if (ImGui::Button("Quitar los que quedaron en caminos u objetos")) {
        terreno_paso_adornos();
        log_ed("adornos quitados: %d", adornos_limpiar());
    }
    ImGui::TextDisabled("Arrastra para poner; con Mayús, borra.");
}
