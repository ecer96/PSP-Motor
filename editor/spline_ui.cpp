// Splines del terreno en la vista: poner, mover y borrar puntos, y su parte de la ventana Terreno.
#include <algorithm>
#include <cmath>

#include "terreno.h"

static int sel = -1, punto = -1;                // la curva elegida y uno de sus puntos
static bool arrastra = false, movio = false;
static float agarre[2];                         // del ratón al punto, para que no brinque
static std::vector<Spline> al_empezar;

static const struct { const char *nombre, *pintura; float ancho, orilla, fondo; } TIPO[] = {
    {"Camino", "camino", 4, 3, 0}, {"Zona", "tierra", 4, 3, 0}, {"Risco", "roca", 3.5f, 2, 12}, {"Río", "arena", 6, 2, 1.5f},
};

static float natural(float x, float z) { return terr.natural(x, z); }
static std::vector<Muestra> muestras(const Spline &s) { return spline_muestras(s, natural); }
static Caja caja(const Spline &s) { return s.lista() ? spline_caja(s, muestras(s), terr.paso) : Caja(); }

bool curvas_arrastrando() { return arrastra; }
void curvas_soltar() { sel = punto = -1; arrastra = false; }

static void acotar()                            // deshacer pudo quitar la elegida
{
    if (sel >= (int)terr.curvas.size()) sel = punto = -1;
    if (sel >= 0 && punto >= (int)terr.curvas[sel].pts.size()) punto = -1;
}

static void borrar_punto()
{
    if (sel < 0 || punto < 0)
        return;
    terreno_paso_curvas(terr.curvas);
    Spline &s = terr.curvas[sel];
    Caja c = caja(s);
    s.pts.erase(s.pts.begin() + punto);
    punto = std::min(punto, (int)s.pts.size() - 1);
    c.juntar(caja(s));
    if (s.pts.empty()) {
        terr.curvas.erase(terr.curvas.begin() + sel);
        sel = -1;
    }
    terreno_recalcular(c);
    terr.sucio = true;
}

// La muestra más cercana de una curva; -1 si está a más de tope.
static int cerca(const std::vector<Muestra> &m, float x, float z, float tope)
{
    int r = -1;
    for (size_t i = 0; i < m.size(); i++) {
        float d = hypotf(m[i].x - x, m[i].z - z);
        if (d < tope) { tope = d; r = (int)i; }
    }
    return r;
}

static void clic(float x, float z)
{
    const float tope = fmaxf(0.5f, ed.cam_dist * 0.02f);
    al_empezar = terr.curvas;
    movio = false;
    float mejor = tope;
    int cs = -1, cp = -1;
    for (int i = 0; i < (int)terr.curvas.size(); i++)           // un punto: se agarra (primero los de la elegida)
        for (int k = 0; k < (int)terr.curvas[i].pts.size(); k++) {
            const PuntoSpline &p = terr.curvas[i].pts[k];
            float d = hypotf(p.x - x, p.z - z) * (i == sel ? 0.5f : 1);
            if (d < mejor) { mejor = d; cs = i; cp = k; }
        }
    if (cs >= 0) {
        sel = cs;
        punto = cp;
        arrastra = true;
        agarre[0] = terr.curvas[sel].pts[punto].x - x;
        agarre[1] = terr.curvas[sel].pts[punto].z - z;
        return;
    }
    int en = -1;                                // sobre la línea de la elegida: un punto en medio
    if (sel >= 0) {
        auto m = muestras(terr.curvas[sel]);
        int i = cerca(m, x, z, tope);
        if (i >= 0 && terr.curvas[sel].pts.size() > 1)
            en = m[i].seg + 1;
        else if (terr.curvas[sel].en_vuelta()) {                // cerrada: en el tramo que quede más cerca
            i = cerca(m, x, z, 1e9f);
            en = i >= 0 ? m[i].seg + 1 : -1;
        }
        if (i < 0 || !terr.curvas[sel].en_vuelta())
            for (int o = 0; en < 0 && o < (int)terr.curvas.size(); o++)
                if (o != sel && cerca(muestras(terr.curvas[o]), x, z, tope) >= 0) { sel = o; punto = -1; return; }
    } else {
        for (int o = 0; o < (int)terr.curvas.size(); o++)
            if (cerca(muestras(terr.curvas[o]), x, z, tope) >= 0) { sel = o; punto = -1; }
        return;
    }
    Spline &s = terr.curvas[sel];
    PuntoSpline p;
    p.ancho = TIPO[s.tipo].ancho;
    const int n = (int)s.pts.size();
    if (en < 0)
        en = punto == 0 && n > 1 ? 0 : n;       // suelto: sigue por la punta elegida
    if (n) p.ancho = s.pts[std::clamp(en - 1, 0, n - 1)].ancho;
    p.x = x;
    p.z = z;
    p.alto = natural(x, z);
    Caja c = caja(s);
    s.pts.insert(s.pts.begin() + en, p);
    punto = en;
    terreno_paso_curvas(al_empezar);
    movio = arrastra = true;
    agarre[0] = agarre[1] = 0;
    c.juntar(caja(s));
    terreno_recalcular(c);
    terr.sucio = true;
    marcar_cambio();
}

void curvas_raton(bool encima)
{
    ImGuiIO &io = ImGui::GetIO();
    acotar();
    if (encima && !io.WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) curvas_soltar();
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) && !arrastra) borrar_punto();
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        arrastra = false;
    float q[3];
    Entidad *e = terreno_entidad();
    if ((!encima && !arrastra) || !e || !terreno_tocar(io.MousePos.x, io.MousePos.y, q))
        return;
    float x = q[0] - e->pos[0], z = q[2] - e->pos[2];
    if (encima && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        clic(x, z);
        return;
    }
    if (!arrastra || sel < 0 || punto < 0 || !(movio ? io.MouseDelta.x != 0 || io.MouseDelta.y != 0 : ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3)))
        return;
    if (!movio)
        terreno_paso_curvas(al_empezar);
    movio = true;
    Spline &s = terr.curvas[sel];
    PuntoSpline &p = s.pts[punto];
    Caja c = caja(s);
    p.x = std::clamp(x + agarre[0], terr.x0, terr.x0 + (terr.nx - 1) * terr.paso);
    p.z = std::clamp(z + agarre[1], terr.z0, terr.z0 + (terr.nz - 1) * terr.paso);
    if (!p.fija) p.alto = natural(p.x, p.z);
    c.juntar(caja(s));
    terreno_recalcular(c);
}

// La línea, sus orillas y sus puntos, encima del suelo.
void curvas_dibujar()
{
    acotar();
    Entidad *e = terreno_entidad();
    if (!e)
        return;
    Mat4 id = m4_identidad();
    rend_modelo(&id);
    rend_textura(nullptr);
    const float tam = fmaxf(0.18f, ed.cam_dist * 0.011f);
    auto alto = [&](float x, float z) { return e->pos[1] + terr.en(terr.h0, x, z) + terr.en(terr.df, x, z) + 0.12f; };
    for (int i = 0; i < (int)terr.curvas.size(); i++) {
        const Spline &s = terr.curvas[i];
        auto m = muestras(s);
        const bool mia = i == sel, orillas = mia && spline_medio(s, 2) > 0;
        const unsigned c = mia ? rgba(0.5f, 0.45f, 0.1f, 1) : rgba(0.1f, 0.35f, 0.5f, 1), borde = rgba(0.45f, 0.45f, 0.45f, 1);
        int n = 0;
        if (m.size() > 1) {
            Vert *v = (Vert *)rend_temp((int)(m.size() * 8 * sizeof(Vert)));
            auto pon = [&](float x, float z, unsigned col) { v[n++] = {0, 0, col, x + e->pos[0], alto(x, z), z + e->pos[2]}; };
            for (size_t k = 0; k + 1 < m.size(); k++) {
                const Muestra &a = m[k], &b = m[k + 1];
                pon(a.x, a.z, c);
                pon(b.x, b.z, c);
                float dx = b.x - a.x, dz = b.z - a.z, l = hypotf(dx, dz);
                if (s.tipo == S_RISCO && k % 4 == 0 && l > 1e-4f) {      // rayitas hacia lo alto
                    float g = 0;
                    if (s.en_vuelta())                                  // cerrado: lo alto es adentro (o afuera, si se hunde)
                        for (size_t j = 0; j + 1 < m.size(); j++) g += m[j].x * m[j + 1].z - m[j + 1].x * m[j].z;
                    float r = (s.lado != (g > 0) ? -1 : 1) * fmaxf(0.8f, ed.cam_dist * 0.02f) / l;
                    pon(a.x, a.z, c);
                    pon(a.x + dz * r, a.z - dx * r, c);
                }
                for (int lado = -1; orillas && l > 1e-4f && lado < 2; lado += 2) {
                    float px = -dz / l * lado * 0.5f, pz = dx / l * lado * 0.5f;
                    pon(a.x + px * a.ancho, a.z + pz * a.ancho, borde);
                    pon(b.x + px * b.ancho, b.z + pz * b.ancho, borde);
                }
            }
            rend_triangulos(v, n, nullptr, n, R_LINEAS | R_SIN_NIEBLA | R_AMBAS_CARAS);
        }
        if (s.pts.empty())
            continue;
        Vert *v = (Vert *)rend_temp((int)(s.pts.size() * 24 * sizeof(Vert)));
        n = 0;
        for (int k = 0; k < (int)s.pts.size(); k++) {           // un rombo por punto; el elegido, blanco y más grande
            const PuntoSpline &p = s.pts[k];
            const bool este = mia && k == punto;
            const float r = tam * (este ? 1.5f : 1), y = alto(p.x, p.z) + r;
            const unsigned col = este ? rgba(0.55f, 0.55f, 0.55f, 1) : p.fija ? rgba(0.5f, 0.2f, 0.1f, 1) : c, osc = este ? rgba(0.4f, 0.4f, 0.4f, 1) : rgba(0.25f, 0.2f, 0.05f, 1);
            for (int g = 0; g < 4; g++)
                for (int arriba = 1; arriba >= -1; arriba -= 2) {
                    float a = g * PI_F / 2, b = a + PI_F / 2, x = p.x + e->pos[0], z = p.z + e->pos[2];
                    unsigned w = (g + (arriba > 0)) & 1 ? col : osc;
                    v[n++] = {0, 0, w, x, y + r * arriba, z};
                    v[n++] = {0, 0, w, x + cosf(a) * r, y, z + sinf(a) * r};
                    v[n++] = {0, 0, w, x + cosf(b) * r, y, z + sinf(b) * r};
                }
        }
        rend_triangulos(v, n, nullptr, n, R_SIN_NIEBLA | R_AMBAS_CARAS);
    }
}

void curvas_nueva(int tipo)
{
    terreno_paso_curvas(terr.curvas);
    Spline s;
    s.tipo = tipo;
    s.orilla = TIPO[tipo].orilla;
    s.fondo = TIPO[tipo].fondo;
    const char *quiere = TIPO[tipo].pintura;
    for (auto &p : terr.pinturas)
        if (p.nombre == quiere) s.pintura = quiere;
    terr.curvas.push_back(s);
    sel = (int)terr.curvas.size() - 1;
    punto = -1;
}

void curvas_ventana()
{
    acotar();
    if (ImGui::Button("+ Camino")) curvas_nueva(S_CAMINO);
    ImGui::SameLine();
    if (ImGui::Button("+ Zona")) curvas_nueva(S_ZONA);
    ImGui::SameLine();
    if (ImGui::Button("+ Risco")) curvas_nueva(S_RISCO);
    ImGui::SameLine();
    if (ImGui::Button("+ Río")) curvas_nueva(S_RIO);
    if (terr.curvas.empty()) {
        ImGui::TextWrapped("Crea una curva y ve dando clic en el suelo para poner sus puntos.");
        return;
    }
    for (int i = 0; i < (int)terr.curvas.size(); i++) {
        const Spline &s = terr.curvas[i];
        char t[96];
        snprintf(t, sizeof(t), "%s %d  (%d puntos)###curva%d", TIPO[s.tipo].nombre, i + 1, (int)s.pts.size(), i);
        if (ImGui::Selectable(t, i == sel)) { sel = i == sel ? -1 : i; punto = -1; }
    }
    if (sel < 0) {
        ImGui::TextDisabled("Elige una para cambiarla o seguirla.");
        return;
    }
    static bool editando = false;               // un deslizador que se arrastra es un solo Ctrl+Z
    std::vector<Spline> antes = terr.curvas;
    Spline &s = terr.curvas[sel];
    bool cambio = false, quitar = false, encima = false;
    ImGui::SeparatorText(TIPO[s.tipo].nombre);
    if (ImGui::BeginCombo("Pintura", s.pintura.empty() ? "ninguna" : s.pintura.c_str())) {
        if (ImGui::Selectable("ninguna", s.pintura.empty())) { s.pintura.clear(); cambio = true; }
        for (auto &p : terr.pinturas)
            if (ImGui::Selectable(p.nombre.c_str(), p.nombre == s.pintura)) { s.pintura = p.nombre; cambio = true; }
        ImGui::EndCombo();
    }
    cambio |= ImGui::SliderFloat("Orilla gastada", &s.gasta, 0, 2, "%.2f m");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Cuánto entra y sale la orilla pintada, para que no se vea cortada");
    const bool risco = s.tipo == S_RISCO;
    if (s.tipo <= S_ZONA) {
        cambio |= ImGui::SliderFloat("Emparejar", &s.empareja, 0, 1, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("1: el suelo queda parejo a lo ancho. 0: solo pinta");
    }
    cambio |= ImGui::SliderFloat(risco ? "Pared" : "Orilla", &s.orilla, risco ? 2 : 0.5f, 15, "%.1f m");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip(risco ? "Lo que mide la pared vista desde arriba: menos es más parada" : "En cuántos metros vuelve al suelo de antes");
    if (risco) {
        float h = s.pts.empty() ? TIPO[S_RISCO].ancho : s.pts[0].ancho, menos = h;
        if (ImGui::SliderFloat("Alto de todo", &h, 0, 15, "%.1f m")) {
            for (auto &p : s.pts) p.ancho = h;
            cambio = true;
        }
        cambio |= ImGui::Checkbox("Cerrado (mesa u hoyo)", &s.cerrada);
        cambio |= ImGui::Checkbox(s.en_vuelta() ? "Hundir" : "Subir del otro lado", &s.lado);
        if (!s.en_vuelta()) cambio |= ImGui::SliderFloat("Regreso", &s.fondo, 1, 40, "%.0f m");
        if (ImGui::IsItemHovered() && !s.en_vuelta()) ImGui::SetTooltip("En cuántos metros lo alto vuelve al suelo de antes");
        for (auto &p : s.pts) menos = fminf(menos, p.ancho);
        // con puntos de altura cada 2 m la pared sale más tendida que en el papel (medido: 0.62); 42 grados es lo que sube un personaje
        ImGui::TextColored(ImVec4(0.95f, 0.8f, 0.4f, 1), menos / s.orilla * 0.62f > 0.9f ? "No se puede trepar" : "Se puede trepar en partes");
    } else if (s.tipo == S_RIO) {
        float w = s.pts.empty() ? TIPO[S_RIO].ancho : s.pts[0].ancho;
        if (ImGui::SliderFloat("Ancho de todo", &w, 3, 30, "%.1f m")) {
            for (auto &p : s.pts) p.ancho = w;
            cambio = true;
        }
        cambio |= ImGui::SliderFloat("Hondo", &s.fondo, 0.2f, 6, "%.1f m");
        cambio |= ImGui::Checkbox("Siempre baja", &s.baja);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Desde la punta más alta el cauce nunca vuelve a subir");
        cambio |= agua_ventana(s);
    } else if (s.tipo == S_CAMINO) {
        float w = s.pts.empty() ? 4 : s.pts[0].ancho;
        if (ImGui::SliderFloat("Ancho de todo", &w, 0.5f, 20, "%.1f m")) {
            for (auto &p : s.pts) p.ancho = w;
            cambio = true;
        }
        cambio |= ImGui::Checkbox("Dar la vuelta (cerrado)", &s.cerrada);
    } else {
        if (ImGui::Checkbox("Altura fija", &s.fija)) {
            cambio = true;
            s.nivel = 0;
            for (auto &p : s.pts) s.nivel += natural(p.x, p.z) / s.pts.size();
        }
        if (s.fija) cambio |= ImGui::DragFloat("Altura", &s.nivel, 0.02f, -50, 200, "%.2f m");
    }
    cambio |= ImGui::Checkbox("Líneas rectas", &s.recta);
    if (punto >= 0) {
        PuntoSpline &p = s.pts[punto];
        ImGui::SeparatorText("Punto");
        ImGui::TextDisabled("%d de %d", punto + 1, (int)s.pts.size());
        if (risco && !s.en_vuelta()) {
            cambio |= ImGui::SliderFloat("Alto", &p.ancho, 0, 15, "%.1f m");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("0 en una punta: el risco nace del suelo poco a poco");
        }
        if (spline_medio(s, 2) > 0) {
            cambio |= ImGui::SliderFloat("Ancho", &p.ancho, s.tipo == S_RIO ? 3 : 0.5f, 30, "%.1f m");
            if (ImGui::Checkbox("Altura fija", &p.fija)) { p.alto = natural(p.x, p.z); cambio = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Entre dos puntos con altura fija el camino sube parejo, como rampa");
            if (p.fija) cambio |= ImGui::DragFloat("Altura", &p.alto, 0.02f, -50, 200, "%.2f m");
        }
        if (ImGui::Button("Borrar punto (Supr)")) { borrar_punto(); return; }
    }
    if (sel + 1 < (int)terr.curvas.size()) encima = ImGui::Button("Poner encima de las demás");
    quitar = ImGui::Button("Borrar curva");
    if (cambio || quitar || encima) {
        if (!editando) terreno_paso_curvas(antes);
        editando = cambio;
        Caja c = caja(antes[sel]);
        c.juntar(caja(s));
        if (quitar || encima) {
            Spline copia = s;
            terr.curvas.erase(terr.curvas.begin() + sel);
            if (encima) terr.curvas.push_back(copia);
            sel = encima ? (int)terr.curvas.size() - 1 : -1;
            if (quitar) punto = -1;
        }
        terreno_recalcular(c);
        terr.sucio = true;
        marcar_cambio();
    }
    if (!ImGui::IsAnyItemActive()) editando = false;
    ImGui::TextWrapped("Clic en el suelo: sigue la curva. Clic en la línea: un punto en medio. Arrastra un punto para moverlo. "
                       "Esc: soltar la curva.");
}
