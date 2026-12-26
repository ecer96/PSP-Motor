// La barra de arriba: Archivo, Editar, Ver y ▶ ■.
#include "editor.h"
#include "imgui.h"

void barra_menu()
{
    if (!ImGui::BeginMainMenuBar())
        return;
    static bool pedir_nombre = false;
    bool pedir_proyecto = false;
    if (ImGui::BeginMenu("Archivo")) {
        if (ImGui::MenuItem("Nuevo proyecto…", nullptr, false, !ed.jugando))
            pedir_proyecto = true;
        if (ImGui::BeginMenu("Abrir proyecto", !ed.jugando)) {
            for (auto &p : proyectos_lista()) {
                std::filesystem::path q(p);
                if (ImGui::MenuItem((q.filename().string() + "##" + p).c_str(), q.parent_path().c_str()))
                    proyecto_abrir(p);
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Nueva escena…", nullptr, false, !ed.jugando))
            pedir_nombre = true;
        if (ImGui::BeginMenu("Abrir escena", !ed.jugando)) {
            for (auto &n : escenas_del_proyecto())
                if (ImGui::MenuItem(n.c_str(), nullptr, ed.escena_ruta == ed.proyecto + "/escenas/" + n + ".escena"))
                    cambiar_de_escena(n);
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Guardar escena", "Ctrl+S", false, !ed.jugando))
            escena_guardar_actual();
        if (ImGui::MenuItem("Volver a cargar escena", nullptr, false, !ed.jugando))
            escena_abrir(ed.escena_ruta);
        ImGui::Separator();
        if (ImGui::MenuItem("Exportar a PSP y abrir PPSSPP", "F7", false, !ed.jugando))
            exportar_psp();
        ImGui::EndMenu();
    }
    ventana_proyecto_nuevo(pedir_proyecto);
    if (pedir_nombre) {
        ImGui::OpenPopup("Nueva escena");
        pedir_nombre = false;
    }
    if (ImGui::BeginPopupModal("Nueva escena", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        static char nombre[MAX_TEXTO] = "";
        if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        bool ok = ImGui::InputTextWithHint("##n", "nombre (sin espacios)", nombre, sizeof(nombre),
                                           ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::TextDisabled("Se guarda la escena actual y se abre la nueva con un suelo.");
        if ((ImGui::Button("Crear") || ok) && nombre[0]) {
            escena_nueva(nombre);
            nombre[0] = 0;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancelar"))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (ImGui::BeginMenu("Editar")) {
        if (ImGui::MenuItem("Deshacer", "Ctrl+Z", false, historial_puede_deshacer()))
            historial_deshacer();
        if (ImGui::MenuItem("Rehacer", "Ctrl+Y", false, historial_puede_rehacer()))
            historial_rehacer();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Ver")) {
        ImGui::MenuItem("Pantalla PSP (480×272)", nullptr, &ed.vista_psp);
        ImGui::MenuItem("Medidor en la vista", nullptr, &ed.ver_medidor);
        ImGui::EndMenu();
    }
    proyecto_menu();
    ImGui::SameLine(ImGui::GetWindowWidth() * 0.5f - 60);
    if (!ed.jugando) {
        if (ImGui::Button("  ▶  "))
            jugar();
    } else {
        if (ImGui::Button("  ■  "))
            parar();
        ImGui::SameLine();
        if (ImGui::Button(ed.pausa ? " ▶| " : " || "))
            ed.pausa = !ed.pausa;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s%s", ed.escena_ruta.c_str(), ed.cambios ? "  *" : "");
    ImGui::EndMainMenuBar();
}
