// Deshacer / rehacer (Ctrl+Z / Ctrl+Y): se guarda la escena como texto cada vez que termina
// un cambio (al soltar el ratón o el campo que se editaba), hasta 100 pasos.
#include <string>
#include <vector>

#include "editor.h"
#include "imgui.h"

static std::vector<std::string> atras, adelante;
static std::string actual;                        // la escena como quedó tras el último cambio
static const size_t MAXIMO = 100;

static std::string texto_escena()
{
    char *t = escena_a_texto(&ed.escena);
    std::string s = t;
    free(t);
    return s;
}

void historial_reiniciar()
{
    atras.clear();
    adelante.clear();
    actual = texto_escena();
}

// Cada cuadro, después de la interfaz: si cambió algo y ya no se está arrastrando, es un paso.
void historial_cuadro()
{
    if (ed.jugando || ImGui::IsAnyItemActive() || ImGui::IsMouseDown(ImGuiMouseButton_Left))
        return;
    static double ultima;
    double ahora = ImGui::GetTime();
    if (ahora - ultima < 0.25)                    // no serializar todos los cuadros
        return;
    ultima = ahora;
    std::string t = texto_escena();
    if (t == actual)
        return;
    atras.push_back(actual);
    if (atras.size() > MAXIMO)
        atras.erase(atras.begin());
    adelante.clear();
    actual = t;
}

static void volver_a(const std::string &t)
{
    int sel = ed.sel;
    escena_de_texto(&ed.escena, t.c_str());
    ed.sel = sel < ed.escena.n ? sel : -1;
    actual = t;
    ed.cambios = true;
}

bool historial_puede_deshacer() { return (!atras.empty() || ed.herramienta == 3) && !ed.jugando; }
bool historial_puede_rehacer() { return (!adelante.empty() || ed.herramienta == 3) && !ed.jugando; }

void historial_deshacer()
{
    if (terreno_deshacer(false))
        return;
    if (!historial_puede_deshacer())
        return;
    if (atras.empty())
        return;
    historial_cuadro();                           // un cambio a medio guardar cuenta
    adelante.push_back(actual);
    std::string t = atras.back();
    atras.pop_back();
    volver_a(t);
    log_ed("deshacer (%d más)", (int)atras.size());
}

void historial_rehacer()
{
    if (terreno_deshacer(true))
        return;
    if (!historial_puede_rehacer())
        return;
    if (adelante.empty())
        return;
    atras.push_back(actual);
    std::string t = adelante.back();
    adelante.pop_back();
    volver_a(t);
    log_ed("rehacer (%d más)", (int)adelante.size());
}
