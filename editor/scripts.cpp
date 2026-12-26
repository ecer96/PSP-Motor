// Scripts del proyecto (scripts/*.c), como los de Unity: cada uno es un componente que se
// arrastra a una entidad. El editor los compila a importado/scripts_N.so y los vuelve a
// cargar solo cuando guardas un archivo; en la PSP se compilan dentro del EBOOT.
#include <dlfcn.h>
#include <unistd.h>

#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>

#include <filesystem>
#include "editor.h"
#include "imgui.h"

namespace fs = std::filesystem;

static void *lib = nullptr;
static std::string lib_ruta;
static int version = 0;
static fs::file_time_type ultima{};
static size_t ultimos = 0;
static double proxima_revision = 0;

extern "C" void motor_log(const char *fmt, ...)
{
    char b[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof(b), fmt, a);
    va_end(a);
    log_ed("%s", b);
}

static fs::path carpeta() { return fs::path(ed.proyecto) / "scripts"; }

static std::vector<fs::path> archivos()
{
    std::vector<fs::path> v;
    if (fs::exists(carpeta()))
        for (auto &it : fs::directory_iterator(carpeta()))
            if (it.path().extension() == ".c")
                v.push_back(it.path());
    std::sort(v.begin(), v.end());
    return v;
}

// Los nombres que declara un archivo con SCRIPT(Nombre, …).
std::vector<std::string> script_tipos(const fs::path &archivo)
{
    std::ifstream f(archivo);
    std::stringstream ss;
    ss << f.rdbuf();
    std::string t = ss.str();
    std::vector<std::string> v;
    static const std::regex re("^\\s*SCRIPT\\s*\\(\\s*([A-Za-z_][A-Za-z0-9_]*)", std::regex::ECMAScript | std::regex::multiline);
    for (std::sregex_iterator it(t.begin(), t.end(), re), fin; it != fin; ++it)
        v.push_back((*it)[1]);
    return v;
}

static bool compilar()
{
    std::string imp = ed.proyecto + "/importado";
    fs::create_directories(imp);
    std::vector<std::string> tipos;
    std::string fuentes;
    for (auto &a : archivos()) {
        for (auto &t : script_tipos(a))
            tipos.push_back(t);
        fuentes += " '" + a.string() + "'";
    }
    {   // registro: la lista de TipoComp de todos los scripts
        std::ofstream r(imp + "/scripts_registro.c");
        r << "/* Hecho por el editor: no tocar. */\n#include \"escena.h\"\n";
        for (auto &t : tipos) r << "extern const TipoComp SCRIPT_" << t << ";\n";
        r << "static const TipoComp *const L[] = {";
        for (auto &t : tipos) r << "&SCRIPT_" << t << ", ";
        r << "0};\nvoid scripts_registrar(void) { comp_poner_scripts(L, " << tipos.size() << "); }\n";
    }
    version++;
    std::string so = imp + "/scripts_" + std::to_string(getpid()) + "_" + std::to_string(version) + ".so";
    std::string reg = imp + "/scripts.log";
    std::string cmd = "cc -shared -fPIC -O1 -g -std=gnu11 -Wall -Wno-unused-parameter -I'" MOTOR_DIR "/nucleo' -I'" + ed.proyecto + "/juego'" +
                      fuentes + " '" + imp + "/scripts_registro.c' -o '" + so + "' -lm > '" + reg + "' 2>&1";
    int r = system(cmd.c_str());
    std::ifstream f(reg);
    std::string linea;
    while (std::getline(f, linea))                   // errores y avisos a la Consola
        log_ed("script: %s", linea.c_str());
    if (r != 0) {
        log_ed("ERROR: los scripts no compilaron (los de antes siguen cargados)");
        return false;
    }
    void *nueva = dlopen(so.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!nueva) {
        log_ed("ERROR al cargar los scripts: %s", dlerror());
        return false;
    }
    auto registrar = (void (*)())dlsym(nueva, "scripts_registrar");
    if (!registrar) {
        dlclose(nueva);
        return false;
    }
    // la escena pasa a texto y vuelve con los componentes nuevos (los datos se conservan)
    char *texto = escena_a_texto(&ed.escena);
    int sel = ed.sel;
    bool cambios = ed.cambios;
    registrar();
    escena_de_texto(&ed.escena, texto);
    free(texto);
    ed.sel = sel < ed.escena.n ? sel : -1;
    ed.cambios = cambios;
    if (lib) {
        dlclose(lib);
        fs::remove(lib_ruta);
    }
    lib = nueva;
    lib_ruta = so;
    log_ed("scripts listos (%d)", (int)tipos.size());
    return true;
}

// Al abrir el editor y luego cada segundo: si cambió algún .c (y no se está jugando), recompila.
void scripts_revisar(double ahora)
{
    if (ahora < proxima_revision || ed.jugando)
        return;
    proxima_revision = ahora + 1.0;
    fs::file_time_type mas{};
    auto lista = archivos();
    for (auto &a : lista)
        mas = std::max(mas, fs::last_write_time(a));
    if (fs::exists(carpeta()))
        for (auto &it : fs::directory_iterator(carpeta()))     // los .h que usan los scripts
            if (it.path().extension() == ".h")
                mas = std::max(mas, it.last_write_time());
    if (mas == ultima && lista.size() == ultimos)
        return;
    bool primera = ultima == fs::file_time_type{} && ultimos == 0;
    ultima = mas;
    ultimos = lista.size();
    if (primera)                                     // restos de otras sesiones
        for (auto &it : fs::directory_iterator(ed.proyecto + "/importado"))
            if (it.path().filename().string().rfind("scripts_", 0) == 0 && it.path().extension() == ".so")
                fs::remove(it.path());
    if (lista.empty() && !lib)
        return;
    compilar();
}

void abrir_con_sistema(const std::string &p)
{
    std::string cmd = "xdg-open '" + p + "' > /dev/null 2>&1 &";
    if (system(cmd.c_str()) != 0)
        log_ed("no pude abrir %s", p.c_str());
}

void script_nuevo(const std::string &nombre)
{
    fs::create_directories(carpeta());
    fs::path p = carpeta() / (nombre + ".c");
    if (!fs::exists(p)) {
        std::ofstream f(p);
        f << "/* " << nombre << ": script del proyecto. Arrástralo a una entidad.\n"
          << "   Guarda el archivo y el editor lo vuelve a cargar solo. Ayuda: nucleo/motor.h */\n"
          << "#include \"motor.h\"\n\n"
          << "typedef struct {\n    float velocidad;   /* sale en el inspector */\n} " << nombre << ";\n\n"
          << "CAMPOS(" << nombre << ",\n    CAMPO(" << nombre << ", velocidad, CT_FLOAT, 0, 20));\n\n"
          << "static void defecto(void *d)\n{\n    " << nombre << " *s = d;\n    s->velocidad = 2;\n}\n\n"
          << "/* al dar ▶ */\nstatic void iniciar(Entidad *e, void *d, Juego *j)\n{\n}\n\n"
          << "/* cada cuadro jugando */\nstatic void actualizar(Entidad *e, void *d, Juego *j, float dt)\n{\n"
          << "    " << nombre << " *s = d;\n    e->rot[1] += s->velocidad * 45 * dt;   /* gira, por ejemplo */\n}\n\n"
          << "SCRIPT(" << nombre << ", \"Lo que hace " << nombre << "\", defecto, iniciar, actualizar, NULL)\n";
        log_ed("script nuevo: %s", p.string().c_str());
    }
    abrir_con_sistema(p.string());
}

// Índice del componente (para arrastrarlo) del script de ese archivo; -1 si no cargó.
int script_indice(const fs::path &archivo)
{
    auto tipos = script_tipos(archivo);
    if (tipos.empty())
        return -1;
    for (int i = 0; i < comp_total(); i++)
        if (comp_es_script(i) && tipos[0] == comp_n(i)->nombre)
            return i;
    return -1;
}
