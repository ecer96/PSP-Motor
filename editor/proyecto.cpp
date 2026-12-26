// Ventana «Proyecto»: los archivos de assets/ y escenas/. Los modelos nuevos o cambiados
// (.gltf .glb .fbx .blend .obj .dae) se importan solos a importado/<nombre>.mpsp, como en Unity.
#include <algorithm>
#include <atomic>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>

#include "terreno.h"
#include "imgui.h"

namespace fs = std::filesystem;

#ifndef MOTOR_DIR
#define MOTOR_DIR "."
#endif

static std::mutex mtx;
static std::vector<std::string> listos;        // nombres recién importados (para recargar)
static std::vector<std::string> mensajes;
static std::atomic<int> importando{0};
static std::vector<std::string> en_cola;

bool es_modelo(const fs::path &p)
{
    std::string e = p.extension().string();
    for (auto &c : e) c = (char)tolower(c);
    return e == ".gltf" || e == ".glb" || e == ".fbx" || e == ".blend" || e == ".obj" || e == ".dae";
}

static std::string salida_de(const fs::path &p)
{
    return ed.proyecto + "/importado/" + p.stem().string() + ".mpsp";
}

static bool hace_falta(const fs::path &p)
{
    std::string s = salida_de(p);
    if (!fs::exists(s))
        return true;
    auto t = fs::last_write_time(s);
    if (fs::last_write_time(p) > t)
        return true;
    fs::path aj = p.string() + ".importar.json";
    if (fs::exists(aj) && fs::last_write_time(aj) > t)
        return true;
    fs::path esc = fs::path(p).replace_extension(".esculpido");      // del editor de terrenos
    if (fs::exists(esc) && fs::last_write_time(esc) > t)
        return true;
    // los .material que usa
    fs::path mats = ed.proyecto + "/assets/materiales";
    if (fs::exists(aj) && fs::exists(mats)) {
        std::ifstream f(aj);
        std::string j((std::istreambuf_iterator<char>(f)), {});
        for (auto &m : fs::directory_iterator(mats))
            if (fs::last_write_time(m.path()) > t && j.find("\"" + m.path().stem().string() + "\"") != std::string::npos)
                return true;
    }
    // la textura que se suelta junto al modelo (<nombre>_color.png)
    fs::path tx = p.parent_path() / (p.stem().string() + "_color.png");
    return fs::exists(tx) && fs::last_write_time(tx) > t;
}

static void importar_en_fondo(fs::path p)
{
    importando++;
    std::thread([p]() {
        std::string out = salida_de(p);
        std::string cmd = "python3 -I '" MOTOR_DIR "/herramientas/importar.py' '" + p.string() + "' '" +
                          out + "' 2>&1";
        FILE *f = popen(cmd.c_str(), "r");
        std::string texto;
        char b[512];
        while (f && fgets(b, sizeof(b), f))
            texto += b;
        int r = f ? pclose(f) : -1;
        std::lock_guard<std::mutex> g(mtx);
        mensajes.push_back((r == 0 ? "importado: " : "ERROR al importar " + p.filename().string() + ": ") +
                           texto);
        if (r == 0)
            listos.push_back(p.stem().string());
        en_cola.erase(std::remove(en_cola.begin(), en_cola.end(), p.string()), en_cola.end());
        importando--;
    }).detach();
}

void proyecto_revisar()
{
    fs::create_directories(ed.proyecto + "/importado");
    fs::create_directories(ed.proyecto + "/escenas");
    fs::create_directories(ed.proyecto + "/assets");
    {
        std::lock_guard<std::mutex> g(mtx);
        for (auto &m : mensajes) {
            while (!m.empty() && m.back() == '\n') m.pop_back();
            log_ed("%s", m.c_str());
        }
        mensajes.clear();
        for (auto &n : listos) {                   // recargar en las entidades que lo usan
            recursos_olvidar(n.c_str());
            miniatura_olvidar(n);
            for (int i = 0; i < ed.escena.n; i++)
                if (n == ed.escena.ent[i].modelo)
                    entidad_modelo(&ed.escena.ent[i], n.c_str());
        }
        if (!listos.empty()) matas_rehacer();      // pudo cambiar el suelo o el modelo de un adorno
        listos.clear();
    }
    for (auto &it : fs::recursive_directory_iterator(ed.proyecto + "/assets")) {
        if (!it.is_regular_file() || !es_modelo(it.path()) || !hace_falta(it.path()))
            continue;
        std::lock_guard<std::mutex> g(mtx);
        if (std::find(en_cola.begin(), en_cola.end(), it.path().string()) != en_cola.end())
            continue;
        en_cola.push_back(it.path().string());
        log_ed("importando %s…", it.path().filename().string().c_str());
        importar_en_fondo(it.path());
    }
}

std::vector<std::string> modelos_importados()
{
    std::vector<std::string> v;
    for (auto &it : fs::directory_iterator(ed.proyecto + "/importado"))
        if (it.path().extension() == ".mpsp")
            v.push_back(it.path().stem().string());
    std::sort(v.begin(), v.end());
    return v;
}

bool escena_abrir(const std::string &ruta)
{
    terreno_cerrar();
    if (escena_cargar(&ed.escena, ruta.c_str()) < 0)
        return false;
    adornos_abrir(ruta);
    agua_cargar(ruta);
    ed.escena_ruta = ruta;
    ed.sel = -1;
    ed.cambios = false;
    prefabs_refrescar();
    ed.cambios = false;
    historial_reiniciar();
    if (!getenv("MOTOR_CAPTURA"))                    // la próxima vez el editor abre esta
        std::ofstream(ed.proyecto + "/ultima_escena.txt") << fs::path(ruta).stem().string() << "\n";
    log_ed("escena abierta: %s (%d entidades)", ruta.c_str(), ed.escena.n);
    return true;
}

bool escena_guardar_actual()
{
    terreno_guardar();
    adornos_guardar();
    agua_escribir();
    if (escena_guardar(&ed.escena, ed.escena_ruta.c_str()) < 0) {
        log_ed("ERROR: no pude guardar %s", ed.escena_ruta.c_str());
        return false;
    }
    ed.cambios = false;
    log_ed("guardada %s", ed.escena_ruta.c_str());
    return true;
}

std::vector<std::string> escenas_del_proyecto()
{
    std::vector<std::string> v;
    for (auto &it : fs::directory_iterator(ed.proyecto + "/escenas"))
        if (it.path().extension() == ".escena")
            v.push_back(it.path().stem().string());
    std::sort(v.begin(), v.end());
    return v;
}

// Guarda la escena actual (si cambió) y abre otra del proyecto.
void cambiar_de_escena(const std::string &nombre)
{
    if (ed.jugando)
        return;
    if (ed.cambios)
        escena_guardar_actual();
    escena_abrir(ed.proyecto + "/escenas/" + nombre + ".escena");
}

void escena_nueva(const std::string &nombre)
{
    if (ed.jugando)
        return;
    if (ed.cambios)
        escena_guardar_actual();
    std::string ruta = ed.proyecto + "/escenas/" + nombre + ".escena";
    if (fs::exists(ruta)) {
        log_ed("ya existe la escena %s: la abro", nombre.c_str());
        escena_abrir(ruta);
        return;
    }
    escena_vaciar(&ed.escena);
    adornos_abrir(ruta);
    agua_cargar(ruta);
    ed.escena_ruta = ruta;
    ed.sel = -1;
    Entidad *s = escena_agregar(&ed.escena, "Suelo");
    entidad_agregar_comp(s, comp_buscar("Suelo"));
    escena_guardar_actual();
    historial_reiniciar();
    log_ed("escena nueva: %s", nombre.c_str());
}

void exportar_psp()
{
    if (ed.cambios)
        escena_guardar_actual();
    std::string escena = fs::path(ed.escena_ruta).stem().string();
    std::string antes;                             // lo recién esculpido se importa antes de copiarlo
    for (int i = 0; i < ed.escena.n; i++) {
        fs::path g = ed.proyecto + "/assets/suelos/" + ed.escena.ent[i].modelo + ".gltf";
        if (ed.escena.ent[i].modelo[0] && fs::exists(g) && hace_falta(g))
            antes += "python3 -I '" MOTOR_DIR "/herramientas/importar.py' '" + g.string() + "' '" + salida_de(g) + "' && ";
    }
    std::string cmd = "( " + antes + "'" MOTOR_DIR "/herramientas/exportar_psp.sh' '" + ed.proyecto + "' '" + escena +
                      "' ) > '" + ed.proyecto + "/exportar.log' 2>&1 &";
    log_ed("exportando a la PSP (escena %s); el registro queda en %s/exportar.log", escena.c_str(),
           ed.proyecto.c_str());
    if (system(cmd.c_str()) != 0)
        log_ed("ERROR al lanzar la exportación");
}

bool modelo_listo(const fs::path &p) { return fs::exists(salida_de(p)) && !hace_falta(p); }

void reimportar(const fs::path &p)
{
    fs::remove(salida_de(p));
    proyecto_revisar();
}
