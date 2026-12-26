// Crear y abrir proyectos. Un proyecto es una carpeta (escenas/, assets/, scripts/, datos/).
// Al cambiar de proyecto el editor guarda, se cierra y se abre de nuevo con el otro: así no se
// mezclan modelos, scripts ni acomodo de ventanas.
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <unistd.h>

#include "editor.h"

namespace fs = std::filesystem;

static std::string siguiente;                    // el proyecto que se abre al salir

static fs::path archivo_recientes()
{
    const char *x = getenv("XDG_CONFIG_HOME"), *h = getenv("HOME");
    return (x && *x ? fs::path(x) : fs::path(h ? h : ".") / ".config") / "motor_psp" / "recientes.txt";
}

static std::string completa(const fs::path &p)
{
    std::error_code e;
    fs::path r = fs::weakly_canonical(p, e);
    return e ? p.string() : r.string();
}

static bool es_proyecto(const fs::path &p)
{
    std::error_code e;
    return fs::is_directory(p / "escenas", e);
}

std::string proyectos_carpeta() { return MOTOR_DIR "/proyectos"; }

// Los recientes primero y luego los que estén en las carpetas del motor.
std::vector<std::string> proyectos_lista()
{
    std::vector<std::string> v;
    auto meter = [&](const fs::path &p) {
        std::string s = completa(p);
        if (es_proyecto(s) && std::find(v.begin(), v.end(), s) == v.end())
            v.push_back(s);
    };
    std::ifstream f(archivo_recientes());
    for (std::string l; std::getline(f, l);)
        if (!l.empty())
            meter(l);
    meter(MOTOR_DIR "/demo");
    std::error_code e;
    for (auto &it : fs::directory_iterator(proyectos_carpeta(), e))
        meter(it.path());
    return v;
}

void proyecto_anotar_reciente()
{
    std::vector<std::string> v = proyectos_lista();
    std::string yo = completa(ed.proyecto);
    v.erase(std::remove(v.begin(), v.end(), yo), v.end());
    v.insert(v.begin(), yo);
    std::error_code e;
    fs::create_directories(archivo_recientes().parent_path(), e);
    std::ofstream f(archivo_recientes());
    for (size_t i = 0; i < v.size() && i < 12; i++)
        f << v[i] << "\n";
}

bool proyecto_abrir(const std::string &carpeta)
{
    if (ed.jugando || !es_proyecto(carpeta)) {
        log_ed("ERROR: %s no es un proyecto (no tiene escenas/)", carpeta.c_str());
        return false;
    }
    if (completa(carpeta) == completa(ed.proyecto))
        return true;
    if (ed.cambios && !escena_guardar_actual())
        return false;                            // no perder lo que no se pudo guardar
    siguiente = completa(carpeta);
    return true;
}

// Copia la plantilla (recursos/plantilla). Devuelve "" si salió bien, o qué pasó.
std::string proyecto_crear(const std::string &nombre, const std::string &donde)
{
    if (nombre.empty() || donde.empty())
        return "Falta el nombre o la carpeta";
    for (unsigned char c : nombre)
        if (!isalnum(c) && c != '_' && c != '-')
            return "Solo letras sin acento, números, - y _";
    fs::path p = fs::path(donde) / nombre;
    std::error_code e;
    if (fs::exists(p, e))
        return "Ya existe " + p.string();
    fs::create_directories(p, e);
    if (!e)
        fs::copy(MOTOR_DIR "/recursos/plantilla", p, fs::copy_options::recursive, e);
    for (const char *d : {"assets", "importado", "datos"})
        if (!e)
            fs::create_directories(p / d, e);
    if (e)
        return "No pude crearlo: " + e.message();
    log_ed("proyecto nuevo: %s", p.string().c_str());
    return proyecto_abrir(p.string()) ? "" : "Se creó, pero no pude guardar la escena actual para cambiarme";
}

bool proyecto_por_cambiar() { return !siguiente.empty(); }

// Con todo ya cerrado: el editor se vuelve a abrir con el otro proyecto.
void proyecto_relanzar()
{
    if (siguiente.empty())
        return;
    execl("/proc/self/exe", "motor_editor", siguiente.c_str(), (char *)nullptr);
    perror("no pude abrir el otro proyecto");
}

void ventana_proyecto_nuevo(bool pedir)
{
    static char nombre[48], donde[512];
    static std::string error;
    if (pedir) {
        nombre[0] = 0;
        error.clear();
        snprintf(donde, sizeof(donde), "%s", proyectos_carpeta().c_str());
        ImGui::OpenPopup("Nuevo proyecto");
    }
    if (!ImGui::BeginPopupModal("Nuevo proyecto", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(460);
    bool ok = ImGui::InputTextWithHint("nombre", "MiJuego", nombre, sizeof(nombre),
                                       ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SetNextItemWidth(460);
    ImGui::InputText("carpeta", donde, sizeof(donde));
    ImGui::TextDisabled("Trae una escena con suelo, un personaje que ya camina y un script de ejemplo.");
    ImGui::TextDisabled("Se guarda lo que tienes abierto y el editor se reabre con el nuevo.");
    if (!error.empty())
        ImGui::TextColored(ImVec4(1, 0.45f, 0.4f, 1), "%s", error.c_str());
    if (ImGui::Button("Crear") || ok) {
        error = proyecto_crear(nombre, donde);
        if (error.empty())
            ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancelar"))
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}
