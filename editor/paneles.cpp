// Jerarquía, Inspector, Componentes, Medidor y Consola.
#include <cstring>
#include <string>

#include "editor.h"
#include "imgui.h"

static void soltar_comp_en(int i)
{
    if (!ImGui::BeginDragDropTarget())
        return;
    if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("COMP")) {
        const TipoComp *t = comp_n(*(const int *)pl->Data);
        if (entidad_agregar_comp(&ed.escena.ent[i], t)) {
            ed.sel = i;
            marcar_cambio();
            log_ed("+ %s a %s", t->nombre, ed.escena.ent[i].nombre);
        }
    }
    ImGui::EndDragDropTarget();
}

const char *const NOMBRES_FORMA[] = {"Cubo", "Esfera", "Cilindro", "Plano"};

// Crea una entidad con una Forma (y Colision, salvo el plano) en p.
Entidad *crear_forma(int forma, const float p[3])
{
    Entidad *e = escena_agregar(&ed.escena, NOMBRES_FORMA[forma]);
    memcpy(e->pos, p, 12);
    const TipoComp *t = comp_buscar("Forma");
    char *d = (char *)entidad_agregar_comp(e, t);
    for (int f = 0; d && f < t->ncampos; f++)
        if (strcmp(t->campos[f].nombre, "forma") == 0)
            *(int *)(d + t->campos[f].offset) = forma;
    if (forma != 3) {
        float *r = (float *)entidad_agregar_comp(e, comp_buscar("Colision"));
        if (r)
            *r = 0.5f;
    }
    ed.sel = ed.escena.n - 1;
    marcar_cambio();
    log_ed("+ %s", e->nombre);
    return e;
}

void ventana_jerarquia()
{
    ImGui::Begin("Jerarquía");
    if (ImGui::Button("+ Crear") && !ed.jugando)
        ImGui::OpenPopup("crear");
    if (ImGui::BeginPopup("crear")) {
        if (ImGui::MenuItem("Vacío")) {
            escena_agregar(&ed.escena, "Entidad");
            ed.sel = ed.escena.n - 1;
            marcar_cambio();
        }
        ImGui::SeparatorText("Objeto 3D");
        float frente[3] = {ed.cam_meta[0], 0, ed.cam_meta[2]};
        for (int f = 0; f < 4; f++)
            if (ImGui::MenuItem(NOMBRES_FORMA[f]))
                crear_forma(f, frente);
        ImGui::EndPopup();
    }
    ImGui::Separator();
    int borrar = -1, duplicar = -1;
    for (int i = 0; i < ed.escena.n; i++) {
        Entidad *e = &ed.escena.ent[i];
        ImGui::PushID(i);
        std::string etiqueta = e->nombre;
        if (e->ncomp) {
            etiqueta += "   ";
            for (int k = 0; k < e->ncomp; k++)
                etiqueta += std::string(k ? ", " : "[") + e->comp[k].tipo->nombre;
            etiqueta += "]";
        }
        // ícono: miniatura del modelo o de la forma, como en Unity
        float lh = ImGui::GetTextLineHeight();
        ImTextureID ic = 0;
        if (e->modelo[0]) {
            ic = miniatura_modelo(e->modelo);
        } else if (const char *f = (const char *)entidad_comp(e, "Forma")) {
            const TipoComp *tf = comp_buscar("Forma");
            for (int c = 0; c < tf->ncampos; c++)
                if (strcmp(tf->campos[c].nombre, "forma") == 0)
                    ic = miniatura_forma(*(const int *)(f + tf->campos[c].offset));
        }
        ImVec2 q = ImGui::GetCursorScreenPos();
        if (ic)
            ImGui::GetWindowDrawList()->AddImage(ic, q, ImVec2(q.x + lh, q.y + lh));
        else
            ImGui::GetWindowDrawList()->AddRect(ImVec2(q.x + 2, q.y + 2), ImVec2(q.x + lh - 2, q.y + lh - 2),
                                                IM_COL32(150, 155, 170, 255), 2);
        ImGui::SetCursorScreenPos(ImVec2(q.x + lh + 4, q.y));
        if (e->prefab[0])                      // las copias de prefab en azul, como en Unity
            ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(120, 180, 255, 255));
        if (ImGui::Selectable(etiqueta.c_str(), ed.sel == i))
            ed.sel = i;
        if (e->prefab[0])
            ImGui::PopStyleColor();
        if (!ed.jugando && ImGui::BeginDragDropSource()) {   // a Proyecto = prefab
            ImGui::SetDragDropPayload("ENTIDAD", &i, sizeof(int));
            ImGui::Text("%s → suéltalo en Proyecto para hacerlo prefab", e->nombre);
            ImGui::EndDragDropSource();
        }
        soltar_comp_en(i);
        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Duplicar", "Ctrl+D")) duplicar = i;
            if (ImGui::MenuItem("Borrar", "Supr")) borrar = i;
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (ImGui::IsWindowFocused() && ed.sel >= 0 && !ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_Delete)) borrar = ed.sel;
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D)) duplicar = ed.sel;
    }
    if (!ed.jugando && duplicar >= 0) {
        Entidad *e = escena_duplicar(&ed.escena, duplicar);
        e->pos[0] += 1.0f;
        ed.sel = ed.escena.n - 1;
        marcar_cambio();
    }
    if (!ed.jugando && borrar >= 0) {
        escena_quitar(&ed.escena, borrar);
        ed.sel = -1;
        marcar_cambio();
    }
    ImGui::End();
}

static bool campo(const Campo &f, char *d)
{
    void *v = d + f.offset;
    float vel = f.max > f.min ? (f.max - f.min) / 300.0f : 0.05f;
    switch (f.tipo) {
    case CT_FLOAT: return ImGui::DragFloat(f.nombre, (float *)v, vel, f.min, f.max, "%.3g");
    case CT_INT:
        if (f.opciones)
            return ImGui::Combo(f.nombre, (int *)v, f.opciones);
        return ImGui::DragInt(f.nombre, (int *)v, 1, (int)f.min, (int)f.max);
    case CT_BOOL: {
        bool b = *(int *)v != 0;
        if (ImGui::Checkbox(f.nombre, &b)) {
            *(int *)v = b;
            return true;
        }
        return false;
    }
    case CT_TEXTO: {
        bool c = ImGui::InputText(f.nombre, (char *)v, MAX_TEXTO, ImGuiInputTextFlags_CharsNoBlank);
        if (ImGui::BeginDragDropTarget()) {                 // soltar aquí una escena o un modelo
            const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("ESCENA");
            if (!pl)
                pl = ImGui::AcceptDragDropPayload("MODELO");
            if (pl) {
                snprintf((char *)v, MAX_TEXTO, "%s", (const char *)pl->Data);
                c = true;
            }
            ImGui::EndDragDropTarget();
        }
        return c;
    }
    case CT_COLOR: return ImGui::ColorEdit3(f.nombre, (float *)v);
    }
    return false;
}

void ventana_inspector()
{
    ImGui::Begin("Inspector");
    if (ed.sel < 0 || ed.sel >= ed.escena.n) {
        ImGui::TextDisabled("Elige algo en la escena o en la jerarquía.");
        ImGui::Separator();
        ImGui::Text("Escena");
        if (ImGui::ColorEdit3("cielo", ed.escena.cielo)) marcar_cambio();
        if (ImGui::DragFloat2("niebla (de, a)", ed.escena.niebla, 0.5f, 0, 300)) marcar_cambio();
        if (ImGui::ColorEdit3("luz", ed.escena.luz)) marcar_cambio();
        ImGui::End();
        return;
    }
    Entidad *e = &ed.escena.ent[ed.sel];
    bool c = false;
    c |= ImGui::InputText("nombre", e->nombre, MAX_TEXTO);
    // modelo: lista de lo importado
    if (ImGui::BeginCombo("modelo", e->modelo[0] ? e->modelo : "(ninguno)")) {
        if (ImGui::Selectable("(ninguno)", !e->modelo[0])) {
            e->modelo[0] = 0;
            e->mod = nullptr;
            c = true;
        }
        for (auto &m : modelos_importados())
            if (ImGui::Selectable(m.c_str(), m == e->modelo)) {
                entidad_modelo(e, m.c_str());
                c = true;
            }
        ImGui::EndCombo();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("MODELO")) {
            entidad_modelo(e, (const char *)pl->Data);
            c = true;
        }
        ImGui::EndDragDropTarget();
    }
    if (e->mod)
        ImGui::TextDisabled("%d tris · %d huesos · %d anims · %.0f KB", e->mod->tris, e->mod->nhuesos,
                            e->mod->nanims, e->mod->bytes / 1024.0f);
    if (e->prefab[0]) {
        ImGui::TextColored(ImVec4(0.47f, 0.7f, 1, 1), "Copia del prefab %s", e->prefab);
        if (ImGui::Button("Aplicar al prefab")) prefab_aplicar(ed.sel);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("El prefab y todas sus copias quedan como esta");
        ImGui::SameLine();
        if (ImGui::Button("Volver al prefab")) prefab_revertir(ed.sel);
        ImGui::SameLine();
        if (ImGui::Button("Desvincular")) { e->prefab[0] = 0; c = true; }
    }
    ImGui::SeparatorText("Transformación");
    c |= ImGui::DragFloat3("posición", e->pos, 0.05f);
    c |= ImGui::DragFloat3("giro (grados)", e->rot, 0.5f);
    c |= ImGui::DragFloat3("escala", e->esc, 0.01f, 0.01f, 100);

    int quitar = -1;
    for (int k = 0; k < e->ncomp; k++) {
        const TipoComp *t = e->comp[k].tipo;
        ImGui::PushID(k);
        bool abierto = ImGui::CollapsingHeader(t->nombre, ImGuiTreeNodeFlags_DefaultOpen);
        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Quitar componente")) quitar = k;
            ImGui::EndPopup();
        }
        if (abierto) {
            ImGui::TextDisabled("%s", t->ayuda);
            for (int f = 0; f < t->ncampos; f++)
                c |= campo(t->campos[f], (char *)e->comp[k].d);
            if (ImGui::SmallButton("Quitar")) quitar = k;
        }
        ImGui::PopID();
    }
    if (quitar >= 0) {
        entidad_quitar_comp(e, quitar);
        c = true;
    }
    ImGui::Separator();
    if (ImGui::BeginCombo("##agregar", "Agregar componente…")) {
        for (int i = 0; i < comp_total(); i++)
            if (ImGui::Selectable(comp_n(i)->nombre)) {
                entidad_agregar_comp(e, comp_n(i));
                c = true;
            }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("(o arrástralo desde «Componentes»)");
    if (c)
        marcar_cambio();
    ImGui::End();
}

void ventana_componentes()
{
    ImGui::Begin("Componentes");
    ImGui::SeparatorText("Objetos 3D");
    for (int f = 0; f < 4; f++) {
        ImGui::PushID(100 + f);
        ImGui::Selectable(NOMBRES_FORMA[f]);
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("FORMA", &f, sizeof(int));
            ImGui::Text("%s", NOMBRES_FORMA[f]);
            ImGui::EndDragDropSource();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Arrástralo a la escena");
        ImGui::PopID();
    }
    ImGui::SeparatorText("Componentes");
    ImGui::TextDisabled("Arrastra uno a la escena, a la jerarquía o al inspector.");
    for (int i = 0; i < comp_total(); i++) {
        ImGui::PushID(i);
        ImGui::Selectable(comp_n(i)->nombre);
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("COMP", &i, sizeof(int));
            ImGui::Text("%s", comp_n(i)->nombre);
            ImGui::EndDragDropSource();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", comp_n(i)->ayuda);
        ImGui::PopID();
    }
    ImGui::End();
}

void ventana_medidor()
{
    ImGui::Begin("Medidor");
    ImGui::Text("Editor: %.0f FPS (%.1f ms, peor %.1f ms)", medida.fps, medida.ms, medida.ms_peor);
    ImGui::SeparatorText("En la PSP (estimado)");
    float mb = 1048576.0f, total = (medida.ram_usada + medida.ram_libre) / mb;
    ImGui::ProgressBar(medida.ram_usada / mb / total, ImVec2(-1, 0),
                       (std::to_string((int)(medida.ram_usada / mb * 10) / 10.0f).substr(0, 4) + " / " +
                        std::to_string((int)total) + " MB de RAM").c_str());
    ImGui::Text("Modelos cargados: %.2f MB", medida.modelos / mb);
    ImGui::Text("VRAM: %.2f / 2 MB (pantallas y profundidad)", medida.vram / mb);
    ImGui::Text("Triángulos en el cuadro: %d", medida.tris);
    ImGui::Text("Modelos en cámara: %d de %d", medida.en_camara, medida.con_modelo);
    if (medida.tris > 12000)
        ImGui::TextColored(ImVec4(1, 0.4f, 0.3f, 1), "Muchos triángulos: la PSP bajaría de 60 FPS");
    if (medida.ram_libre < 2 * 1048576)
        ImGui::TextColored(ImVec4(1, 0.4f, 0.3f, 1), "Casi sin RAM en la PSP");
    proyecto_panel();
    ImGui::TextDisabled("Los FPS reales de la PSP salen en el medidor (L + SELECT).");
    ImGui::End();
}

void ventana_consola()
{
    ImGui::Begin("Consola");
    if (ImGui::SmallButton("Limpiar"))
        ed.consola.clear();
    ImGui::Separator();
    ImGui::BeginChild("lineas");
    for (auto &l : ed.consola)
        ImGui::TextUnformatted(l.c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4)
        ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
    ImGui::End();
}
