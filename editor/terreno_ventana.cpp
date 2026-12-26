// Ventana «Terreno»: los modos del pincel, las pinturas y los splines (spline_ui.cpp).
#include <algorithm>
#include <cstring>
#include <filesystem>

#include "imgui.h"
#include "imgui_internal.h"
#include "terreno.h"

#ifndef MOTOR_DIR
#define MOTOR_DIR "."
#endif

static void crear_terreno()
{
    Entidad *s = nullptr;
    for (int i = 0; i < ed.escena.n && !s; i++)
        if (entidad_comp(&ed.escena.ent[i], "Suelo")) s = &ed.escena.ent[i];
    if (!s || s->modelo[0]) {
        ImGui::TextWrapped("Esta escena no tiene un Suelo libre. Agrega una entidad con el componente Suelo.");
        return;
    }
    const float *m = (const float *)entidad_comp(s, "Suelo");
    ImGui::TextWrapped("El suelo de esta escena es liso: %.0f × %.0f m.", m[0], m[1]);
    if (!ImGui::Button("Hacerlo terreno"))
        return;
    std::string escena = std::filesystem::path(ed.escena_ruta).stem().string(), nombre = "suelo_" + escena;
    if (!std::filesystem::exists(terreno_archivo(nombre, ".gltf"))) {
        std::string cmd = "python3 -I '" MOTOR_DIR "/herramientas/terreno_nuevo.py' '" + ed.proyecto + "' '" + escena +
                          "' " + std::to_string(m[0]) + " " + std::to_string(m[1]);
        if (system(cmd.c_str()) != 0) {
            log_ed("ERROR: no pude hacer el terreno");
            return;
        }
    }
    entidad_modelo(s, nombre.c_str());          // aparece solo cuando termina de importarse
    marcar_cambio();
    proyecto_revisar();
}

static void pie_ventana()
{
    ImGui::BeginDisabled(!terr.sucio && !ed.cambios);
    if (ImGui::Button("Guardar (Ctrl+S)")) escena_guardar_actual();
    ImGui::EndDisabled();
    ImGui::TextDisabled("Ctrl+Z deshace trazos: %d", (int)terr.atras.size());
    ImGui::End();
}

void ventana_terreno()
{
    static int antes = -1;
    if (ImGuiWindow *ins = ImGui::FindWindowByName("Inspector"))
        ImGui::SetNextWindowDockID(ins->DockId, ImGuiCond_FirstUseEver);
    if (ed.herramienta == 3 && antes != 3)
        ImGui::SetNextWindowFocus();
    antes = ed.herramienta;
    if (!ImGui::Begin("Terreno", nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
        ImGui::End();
        return;
    }
    if (ed.herramienta != 3) {
        if (ImGui::Button("Usar el pincel (4)")) ed.herramienta = 3;
        ImGui::End();
        return;
    }
    if (terr.modelo.empty()) {
        if (terreno_entidad()) ImGui::TextWrapped("No se pudo abrir el terreno; mira la Consola.");
        else crear_terreno();
        ImGui::End();
        return;
    }
    const char *modos[] = {"Subir", "Bajar", "Alisar", "Aplanar", "Restaurar", "Pintar", "Spline", "Adornos"};
    const char *ayudas[] = {"Sube el suelo (Mayús: lo baja)", "Baja el suelo (Mayús: lo sube)", "Quita picos y bordes",
                            "Lo deja a la altura donde diste clic", "Vuelve a la altura original",
                            "Pinta el suelo (Mayús: quita la pintura)",
                            "Caminos, zonas, riscos y ríos con puntos que se pueden volver a mover",
                            "Pasto, flores o piedras, muchos de una pasada (Mayús: los borra)"};
    for (int i = 0; i < 8; i++) {
        if (i % 3) ImGui::SameLine();
        if (ImGui::RadioButton(modos[i], pin.modo == i)) pin.modo = i;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", ayudas[i]);
    }
    if (pin.modo == T_ADORNOS) {
        adornos_ventana();
        pie_ventana();
        return;
    }
    if (pin.modo == T_SPLINE) {
        curvas_ventana();
        ImGui::Checkbox("Los objetos siguen al suelo", &pin.mover_cosas);
        pie_ventana();
        return;
    }
    ImGui::SliderFloat("Tamaño", &pin.radio, 1, 30, "%.1f m", ImGuiSliderFlags_Logarithmic);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("También con las teclas [ y ]");
    ImGui::SliderFloat("Fuerza", &pin.fuerza, 0.05f, 1, "%.2f");
    if (pin.modo == T_PINTAR) {
        formas_ventana();
        ImGui::SeparatorText("Pintura");
        for (int i = -1; i < (int)terr.pinturas.size(); i++) {
            ImGui::PushID(i);
            if (i >= 0) {                       // su color promedio
                const Terreno::Imagen &im = terr.pinturas[i];
                float s[3] = {0, 0, 0};
                for (int k = 0; k < im.w * im.h; k += 7)
                    for (int e = 0; e < 3; e++) s[e] += im.px[k * 4 + e];
                float n = (im.w * im.h + 6) / 7 * 255.0f;
                ImGui::ColorButton("##c", ImVec4(s[0] / n, s[1] / n, s[2] / n, 1), ImGuiColorEditFlags_NoTooltip, ImVec2(20, 20));
                ImGui::SameLine();
            }
            if (ImGui::Selectable(i < 0 ? "quitar pintura" : terr.pinturas[i].nombre.c_str(), pin.pintura == i)) pin.pintura = i;
            ImGui::PopID();
        }
        ImGui::TextDisabled("Más pinturas: assets/pinturas/*.png");
    } else {
        ImGui::Checkbox("Los objetos siguen al suelo", &pin.mover_cosas);
    }
    pie_ventana();
}
