// Ventana «Materiales»: los .material del proyecto (ver herramientas/materiales.py). Al guardar,
// los modelos que usan ese material se vuelven a importar solos.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "editor.h"
#include "imgui.h"
#include "imgui_internal.h"

namespace fs = std::filesystem;

static const char *const CAPAS[] = {"opaca", "mezcla", "multiplicar", "agua", "invisible"};
static const char *const LUCES[] = {"unity", "blender", "ninguna"};

struct Material {
    std::string nota;            // la primera línea «# …» del archivo
    int capa = 0, luz = 0;
    bool contorno = true, doble = false;
    float color[4] = {1, 1, 1, 1}, mover[2] = {0, 0};
};

static std::string elegido;
static Material mat;
static bool cambiado = false;

static fs::path ruta_de(const std::string &n) { return ed.proyecto + "/assets/materiales/" + n + ".material"; }

static int indice(const char *const *lista, int n, const std::string &v)
{
    for (int i = 0; i < n; i++)
        if (v == lista[i])
            return i;
    return 0;
}

static Material leer(const std::string &n)
{
    Material m;
    std::ifstream f(ruta_de(n));
    std::string linea, k, v;
    while (std::getline(f, linea)) {
        if (!linea.empty() && linea[0] == '#') {
            if (m.nota.empty()) m.nota = linea.substr(linea.find_first_not_of("# ") == std::string::npos ? 1 : linea.find_first_not_of("# "));
            continue;
        }
        std::istringstream s(linea);
        if (!(s >> k)) continue;
        if (k == "color") s >> m.color[0] >> m.color[1] >> m.color[2] >> m.color[3];
        else if (k == "mover") s >> m.mover[0] >> m.mover[1];
        else if (k == "contorno") { int c = 0; s >> c; m.contorno = c != 0; }
        else if (k == "caras") { int c = 1; s >> c; m.doble = c == 2; }
        else if (k == "capa") { s >> v; m.capa = indice(CAPAS, 5, v); }
        else if (k == "luz") { s >> v; m.luz = indice(LUCES, 3, v); }
    }
    return m;
}

static void guardar(const std::string &n, const Material &m)
{
    fs::create_directories(ruta_de(n).parent_path());
    std::ofstream f(ruta_de(n));
    if (!m.nota.empty())
        f << "# " << m.nota << "\n";
    f << "capa " << CAPAS[m.capa] << "\nluz " << LUCES[m.luz] << "\ncontorno " << (m.contorno ? 1 : 0) << (m.doble ? "\ncaras 2" : "") << "\ncolor "
      << m.color[0] << " " << m.color[1] << " " << m.color[2] << " " << m.color[3] << "\nmover " << m.mover[0] << " "
      << m.mover[1] << "\n";
}

void ventana_materiales()
{
    if (ImGuiWindow *ins = ImGui::FindWindowByName("Inspector"))      // la primera vez, junto al Inspector
        ImGui::SetNextWindowDockID(ins->DockId, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Materiales", nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
        ImGui::End();
        return;
    }
    std::vector<std::string> todos;
    fs::path dir = ed.proyecto + "/assets/materiales";
    if (fs::exists(dir))
        for (auto &a : fs::directory_iterator(dir))
            if (a.path().extension() == ".material")
                todos.push_back(a.path().stem().string());
    std::sort(todos.begin(), todos.end());
    static char nuevo[48] = "";
    ImGui::SetNextItemWidth(140);
    ImGui::InputTextWithHint("##nuevo", "nombre", nuevo, sizeof(nuevo));
    ImGui::SameLine();
    bool sirve = nuevo[0] && !strpbrk(nuevo, "/\\ .\"") && !fs::exists(ruta_de(nuevo));
    ImGui::BeginDisabled(!sirve);
    if (ImGui::Button("+ Crear")) {
        guardar(nuevo, Material());
        elegido = nuevo;
        mat = leer(elegido);
        cambiado = false;
        nuevo[0] = 0;
    }
    ImGui::EndDisabled();
    for (auto &n : todos)
        if (ImGui::Selectable(n.c_str(), n == elegido) && n != elegido) {
            elegido = n;
            mat = leer(n);
            cambiado = false;
        }
    if (elegido.empty() || !fs::exists(ruta_de(elegido))) {
        ImGui::TextDisabled("Elige un material para cambiarlo.");
        ImGui::End();
        return;
    }
    ImGui::SeparatorText(elegido.c_str());
    if (!mat.nota.empty())
        ImGui::TextWrapped("%s", mat.nota.c_str());
    cambiado |= ImGui::Combo("Capa", &mat.capa, CAPAS, 5);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("opaca: normal\nmezcla: transparente\nmultiplicar: oscurece o aclara lo de abajo\nagua: transparente y marca el nivel del agua\ninvisible: no se ve, solo estorba el paso");
    ImGui::BeginDisabled(mat.capa >= 2);
    cambiado |= ImGui::Combo("Luz", &mat.luz, LUCES, 3);
    ImGui::EndDisabled();
    ImGui::BeginDisabled(mat.capa != 0);
    cambiado |= ImGui::Checkbox("Contorno de tinta", &mat.contorno);
    cambiado |= ImGui::Checkbox("Por los dos lados", &mat.doble);
    ImGui::EndDisabled();
    cambiado |= ImGui::ColorEdit4("Color", mat.color);
    cambiado |= ImGui::DragFloat2("Mover textura", mat.mover, 0.001f, -2, 2, "%.3f");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Vueltas por segundo. Se ve al dar ▶");
    ImGui::BeginDisabled(!cambiado || ed.jugando);
    if (ImGui::Button("Guardar")) {
        guardar(elegido, mat);
        cambiado = false;
        log_ed("material %s guardado: se reimportan los modelos que lo usan", elegido.c_str());
    }
    ImGui::SameLine();
    if (ImGui::Button("Deshacer cambios")) {
        mat = leer(elegido);
        cambiado = false;
    }
    ImGui::EndDisabled();
    ImGui::End();
}
