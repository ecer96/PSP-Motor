// Prefabs como en Unity: una entidad armada (modelo + componentes) guardada en
// assets/…/<nombre>.prefab. Sus copias en las escenas guardan su propio nombre, posición,
// giro y escala; lo demás sale del prefab. «Aplicar» cambia el prefab y todas sus copias.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "editor.h"

namespace fs = std::filesystem;

// El bloque «entidad … fin» de la entidad i, tal como se guarda en la escena.
static std::string bloque(int i)
{
    char *t = escena_a_texto(&ed.escena);
    std::string s = t;
    free(t);
    size_t p = 0;
    for (int k = 0; k <= i; k++) {
        p = s.find("\nentidad ", p);
        if (p == std::string::npos)
            return "";
        p++;
    }
    size_t fin = s.find("\nfin\n", p);
    return s.substr(p, fin == std::string::npos ? std::string::npos : fin + 5 - p);
}

std::string prefab_ruta(const std::string &nombre)
{
    for (auto &it : fs::recursive_directory_iterator(ed.proyecto + "/assets"))
        if (it.path().extension() == ".prefab" && it.path().stem() == nombre)
            return it.path().string();
    return "";
}

// Copia modelo y componentes del prefab a la entidad (se queda con nombre y transformación).
static bool copiar_de(Entidad *e, const std::string &ruta, bool con_giro_y_escala = false)
{
    Escena tmp;
    escena_iniciar(&tmp);
    if (escena_cargar(&tmp, ruta.c_str()) < 0 || tmp.n < 1) {
        escena_vaciar(&tmp);
        return false;
    }
    const Entidad *o = &tmp.ent[0];
    if (con_giro_y_escala) {                     // al poner una copia nueva
        memcpy(e->rot, o->rot, 12);
        memcpy(e->esc, o->esc, 12);
    }
    while (e->ncomp)
        entidad_quitar_comp(e, e->ncomp - 1);
    free(e->crudo);
    e->crudo = o->crudo ? strdup(o->crudo) : nullptr;
    if (o->modelo[0]) {
        entidad_modelo(e, o->modelo);
    } else {
        e->modelo[0] = 0;
        e->mod = nullptr;
    }
    for (int k = 0; k < o->ncomp; k++) {
        const TipoComp *t = o->comp[k].tipo;
        void *d = entidad_agregar_comp(e, t);
        if (d)
            memcpy(d, o->comp[k].d, t->tam);
    }
    escena_vaciar(&tmp);
    return true;
}

// Al abrir una escena: las copias toman lo último de su prefab.
void prefabs_refrescar()
{
    int n = 0;
    for (int i = 0; i < ed.escena.n; i++) {
        Entidad *e = &ed.escena.ent[i];
        if (!e->prefab[0])
            continue;
        std::string r = prefab_ruta(e->prefab);
        if (r.empty()) {
            log_ed("AVISO: %s es copia del prefab %s, que ya no está", e->nombre, e->prefab);
            continue;
        }
        n += copiar_de(e, r);
    }
    if (n)
        log_ed("%d copias de prefabs al día", n);
}

// Entidad → prefab nuevo en la carpeta dir (desde la Jerarquía arrastrada a Proyecto).
void prefab_crear(int i, const fs::path &dir)
{
    Entidad *e = &ed.escena.ent[i];
    std::string nombre = e->nombre;
    for (auto &c : nombre)
        if (c == ' ') c = '_';
    if (!prefab_ruta(nombre).empty()) {
        log_ed("ya hay un prefab %s: usa «Aplicar» en el inspector para cambiarlo", nombre.c_str());
        return;
    }
    snprintf(e->prefab, MAX_TEXTO, "%s", nombre.c_str());
    std::ofstream f(dir / (nombre + ".prefab"));
    f << "escena 1\n\n" << bloque(i);
    marcar_cambio();
    log_ed("prefab nuevo: %s", (dir / (nombre + ".prefab")).string().c_str());
}

// «Aplicar»: la entidad pasa a ser el prefab y todas sus copias de esta escena se ponen igual.
void prefab_aplicar(int i)
{
    Entidad *e = &ed.escena.ent[i];
    std::string r = prefab_ruta(e->prefab);
    if (r.empty())
        return;
    {
        std::ofstream f(r);
        f << "escena 1\n\n" << bloque(i);
    }
    int n = 0;
    for (int k = 0; k < ed.escena.n; k++)
        if (k != i && strcmp(ed.escena.ent[k].prefab, e->prefab) == 0)
            n += copiar_de(&ed.escena.ent[k], r);
    marcar_cambio();
    log_ed("prefab %s guardado; %d copias más en esta escena (las de otras escenas, al abrirlas)", e->prefab, n);
}

void prefab_revertir(int i)
{
    Entidad *e = &ed.escena.ent[i];
    if (copiar_de(e, prefab_ruta(e->prefab)))
        marcar_cambio();
}

// Pone una copia del prefab en p.
void prefab_poner(const std::string &ruta, const float p[3])
{
    std::string nombre = fs::path(ruta).stem().string();
    Entidad *e = escena_agregar(&ed.escena, nombre.c_str());
    snprintf(e->prefab, MAX_TEXTO, "%s", nombre.c_str());
    if (!copiar_de(e, ruta, true)) {
        escena_quitar(&ed.escena, ed.escena.n - 1);
        log_ed("ERROR: no pude leer %s", ruta.c_str());
        return;
    }
    memcpy(e->pos, p, 12);
    ed.sel = ed.escena.n - 1;
    marcar_cambio();
    log_ed("+ %s (prefab)", nombre.c_str());
}

// Para la miniatura del cuadrito: el modelo o la forma que tiene el prefab.
std::string prefab_modelo(const std::string &ruta)
{
    std::ifstream f(ruta);
    std::string l;
    while (std::getline(f, l)) {
        std::istringstream is(l);
        std::string pal, val;
        is >> pal >> val;
        if (pal == "modelo")
            return val;
    }
    return "";
}
