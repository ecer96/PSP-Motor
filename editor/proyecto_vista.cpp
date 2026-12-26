// Ventana «Proyecto» como la de Unity: árbol de carpetas a la izquierda y, a la derecha, los
// archivos de la carpeta en cuadritos con miniatura (modelos y objetos 3D) o ícono (escenas,
// scripts, carpetas). Se arrastran a la escena, a la jerarquía o al inspector.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "editor.h"
#include "imgui.h"

namespace fs = std::filesystem;

enum Tipo { T_CARPETA, T_MODELO, T_ESCENA, T_SCRIPT, T_IMAGEN, T_OTRO, T_FORMA, T_PREFAB };

static fs::path actual;                 // carpeta que se ve a la derecha ("" = Objetos 3D)
static bool en_objetos = false;
static float lado = 84;
static std::string elegido;
static char filtro[64] = "";

static Tipo tipo_de(const fs::directory_entry &h)
{
    if (h.is_directory()) return T_CARPETA;
    std::string e = h.path().extension().string();
    for (auto &c : e) c = (char)tolower(c);
    if (e == ".escena") return T_ESCENA;
    if (e == ".c") return T_SCRIPT;
    if (e == ".prefab") return T_PREFAB;
    if (e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".tga") return T_IMAGEN;
    if (es_modelo(h.path())) return T_MODELO;
    return T_OTRO;
}

static bool oculto(const fs::path &p)
{
    std::string n = p.filename().string(), e = p.extension().string();
    return n[0] == '.' || e == ".bin" || e == ".json" || e == ".mpsp" || e == ".log" || e == ".so";
}

// ---- íconos dibujados (sin imágenes) ----
static void icono(ImDrawList *dl, ImVec2 a, float s, Tipo t)
{
    auto P = [&](float x, float y) { return ImVec2(a.x + x * s, a.y + y * s); };
    switch (t) {
    case T_CARPETA:
        dl->AddRectFilled(P(0.10f, 0.22f), P(0.45f, 0.34f), IM_COL32(214, 168, 70, 255), s * 0.04f);
        dl->AddRectFilled(P(0.10f, 0.30f), P(0.90f, 0.80f), IM_COL32(232, 186, 84, 255), s * 0.05f);
        break;
    case T_ESCENA:                       // un paisajito: cielo, sol, cerro y pasto
        dl->AddRectFilled(P(0.10f, 0.18f), P(0.90f, 0.82f), IM_COL32(120, 170, 225, 255), s * 0.06f);
        dl->AddCircleFilled(P(0.70f, 0.36f), s * 0.08f, IM_COL32(255, 220, 110, 255));
        dl->AddTriangleFilled(P(0.18f, 0.66f), P(0.42f, 0.36f), P(0.66f, 0.66f), IM_COL32(90, 130, 90, 255));
        dl->AddRectFilled(P(0.10f, 0.62f), P(0.90f, 0.82f), IM_COL32(110, 175, 80, 255), s * 0.06f,
                          ImDrawFlags_RoundCornersBottom);
        break;
    case T_SCRIPT: {                     // una hoja con la esquina doblada y una «C»
        dl->AddRectFilled(P(0.20f, 0.12f), P(0.80f, 0.88f), IM_COL32(236, 236, 240, 255), s * 0.04f);
        dl->AddTriangleFilled(P(0.62f, 0.12f), P(0.80f, 0.12f), P(0.80f, 0.30f), IM_COL32(150, 150, 160, 255));
        dl->AddCircleFilled(P(0.50f, 0.56f), s * 0.18f, IM_COL32(90, 150, 90, 255));
        ImFont *f = ImGui::GetFont();
        float fs_ = s * 0.26f;
        ImVec2 ts = f->CalcTextSizeA(fs_, FLT_MAX, 0, "C");
        dl->AddText(f, fs_, ImVec2(a.x + 0.5f * s - ts.x * 0.5f, a.y + 0.56f * s - ts.y * 0.5f),
                    IM_COL32_WHITE, "C");
        break;
    }
    case T_IMAGEN:
        dl->AddRectFilled(P(0.14f, 0.20f), P(0.86f, 0.80f), IM_COL32(200, 200, 210, 255), s * 0.04f);
        dl->AddTriangleFilled(P(0.20f, 0.74f), P(0.42f, 0.44f), P(0.62f, 0.74f), IM_COL32(110, 140, 110, 255));
        dl->AddCircleFilled(P(0.68f, 0.38f), s * 0.07f, IM_COL32(240, 200, 90, 255));
        break;
    case T_MODELO:                       // mientras se importa: un cubo de alambre
    case T_FORMA:
        dl->AddQuad(P(0.30f, 0.34f), P(0.62f, 0.26f), P(0.80f, 0.40f), P(0.48f, 0.48f), IM_COL32(170, 190, 230, 255), 2);
        dl->AddLine(P(0.30f, 0.34f), P(0.30f, 0.70f), IM_COL32(170, 190, 230, 255), 2);
        dl->AddLine(P(0.48f, 0.48f), P(0.48f, 0.84f), IM_COL32(170, 190, 230, 255), 2);
        dl->AddLine(P(0.80f, 0.40f), P(0.80f, 0.76f), IM_COL32(170, 190, 230, 255), 2);
        dl->AddLine(P(0.30f, 0.70f), P(0.48f, 0.84f), IM_COL32(170, 190, 230, 255), 2);
        dl->AddLine(P(0.48f, 0.84f), P(0.80f, 0.76f), IM_COL32(170, 190, 230, 255), 2);
        break;
    case T_PREFAB: {                     // cubo azul, como en Unity
        ImU32 c1 = IM_COL32(90, 160, 240, 255), c2 = IM_COL32(60, 120, 200, 255), c3 = IM_COL32(120, 185, 250, 255);
        dl->AddQuadFilled(P(0.50f, 0.18f), P(0.84f, 0.34f), P(0.50f, 0.50f), P(0.16f, 0.34f), c3);
        dl->AddQuadFilled(P(0.16f, 0.34f), P(0.50f, 0.50f), P(0.50f, 0.86f), P(0.16f, 0.70f), c1);
        dl->AddQuadFilled(P(0.50f, 0.50f), P(0.84f, 0.34f), P(0.84f, 0.70f), P(0.50f, 0.86f), c2);
        break;
    }
    default:
        dl->AddRectFilled(P(0.22f, 0.12f), P(0.78f, 0.88f), IM_COL32(170, 170, 178, 255), s * 0.04f);
    }
}

// Un cuadrito: imagen o ícono, nombre abajo. Devuelve true con doble clic.
static bool cuadro(const std::string &id, const std::string &nombre, Tipo t, ImTextureID tex, bool *arrastrar)
{
    ImGui::PushID(id.c_str());
    ImVec2 a = ImGui::GetCursorScreenPos();
    float alto_txt = ImGui::GetTextLineHeight() * 2 + 4;
    bool sel = elegido == id;
    if (ImGui::InvisibleButton("c", ImVec2(lado, lado + alto_txt)))
        elegido = id;
    bool doble = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    if (sel || ImGui::IsItemHovered())
        dl->AddRectFilled(a, ImVec2(a.x + lado, a.y + lado + alto_txt),
                          sel ? IM_COL32(60, 90, 150, 255) : IM_COL32(60, 62, 70, 255), 4);
    if (tex)
        dl->AddImage(tex, ImVec2(a.x + 4, a.y + 4), ImVec2(a.x + lado - 4, a.y + lado - 4));
    else
        icono(dl, a, lado, t);
    // nombre en dos renglones como mucho, centrado
    std::string n = nombre;
    float ancho = lado - 4;
    ImFont *f = ImGui::GetFont();
    float fs_ = ImGui::GetFontSize();
    while (n.size() > 3 && f->CalcTextSizeA(fs_, FLT_MAX, ancho, n.c_str()).y > alto_txt - 4)
        n = n.substr(0, n.size() - 4) + "…";
    ImVec2 ts = f->CalcTextSizeA(fs_, FLT_MAX, ancho, n.c_str());
    dl->AddText(f, fs_, ImVec2(a.x + (lado - std::min(ts.x, ancho)) * 0.5f, a.y + lado + 1), IM_COL32(225, 225, 230, 255),
                n.c_str(), nullptr, ancho);
    ImGui::PopID();
    *arrastrar = ImGui::BeginDragDropSource();   // al final: abre su propia ventanita
    return doble;
}

static void arbol(const fs::path &dir, const char *etiqueta)
{
    bool hijos = false;
    for (auto &h : fs::directory_iterator(dir))
        if (h.is_directory() && !oculto(h.path()))
            hijos = true;
    ImGuiTreeNodeFlags fl = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth |
                            ImGuiTreeNodeFlags_DefaultOpen;
    if (!hijos) fl |= ImGuiTreeNodeFlags_Leaf;
    if (!en_objetos && actual == dir) fl |= ImGuiTreeNodeFlags_Selected;
    bool abierto = ImGui::TreeNodeEx(dir.string().c_str(), fl, "%s", etiqueta);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        actual = dir;
        en_objetos = false;
    }
    if (!abierto)
        return;
    std::vector<fs::path> sub;
    for (auto &h : fs::directory_iterator(dir))
        if (h.is_directory() && !oculto(h.path()))
            sub.push_back(h.path());
    std::sort(sub.begin(), sub.end());
    for (auto &s : sub)
        arbol(s, s.filename().string().c_str());
    ImGui::TreePop();
}

static void barra()
{
    static int pedido = 0;               // 1 escena, 2 script, 3 carpeta
    static const char *que[] = {"", "Escena nueva", "Script nuevo", "Carpeta nueva"};
    if (ImGui::Button("+ Crear"))
        ImGui::OpenPopup("crear");
    bool abrir_nombre = false;
    if (ImGui::BeginPopup("crear")) {
        if (ImGui::MenuItem("Escena")) { pedido = 1; abrir_nombre = true; }
        if (ImGui::MenuItem("Script")) { pedido = 2; abrir_nombre = true; }
        if (ImGui::MenuItem("Carpeta", nullptr, false, !en_objetos)) { pedido = 3; abrir_nombre = true; }
        ImGui::EndPopup();
    }
    if (abrir_nombre)
        ImGui::OpenPopup("nombre");
    if (ImGui::BeginPopup("nombre")) {
        static char n[MAX_TEXTO] = "";
        ImGui::TextUnformatted(que[pedido]);
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        bool ok = ImGui::InputTextWithHint("##n", "nombre (sin espacios)", n, sizeof(n),
                                           ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if ((ImGui::Button("Crear") || ok) && n[0]) {
            if (pedido == 1) {
                escena_nueva(n);
                actual = ed.proyecto + "/escenas";
            } else if (pedido == 2) {
                script_nuevo(n);
                actual = ed.proyecto + "/scripts";
            } else if (pedido == 3) {
                fs::create_directories(actual / n);
            }
            en_objetos = false;
            n[0] = 0;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140);
    ImGui::InputTextWithHint("##filtro", "buscar", filtro, sizeof(filtro));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100);
    ImGui::SliderFloat("##lado", &lado, 48, 160, "tamaño");
    ImGui::SameLine();
    if (en_objetos)
        ImGui::TextDisabled("Objetos 3D: arrástralos a la escena");
    else
        ImGui::TextDisabled("%s", fs::relative(actual, ed.proyecto).string().c_str());
}

static bool pasa_filtro(const std::string &n)
{
    if (!filtro[0]) return true;
    std::string a = n, b = filtro;
    for (auto &c : a) c = (char)tolower(c);
    for (auto &c : b) c = (char)tolower(c);
    return a.find(b) != std::string::npos;
}

static void cuadricula()
{
    int por_fila = std::max(1, (int)((ImGui::GetContentRegionAvail().x + 8) / (lado + 8)));
    int k = 0;
    auto siguiente = [&]() {
        if (++k % por_fila) ImGui::SameLine(0, 8);
    };
    if (en_objetos) {
        for (int f = 0; f < 4; f++) {
            bool arr;
            cuadro("forma" + std::to_string(f), NOMBRES_FORMA[f], T_FORMA, miniatura_forma(f), &arr);
            if (arr) {
                ImGui::SetDragDropPayload("FORMA", &f, sizeof(int));
                ImGui::Text("%s", NOMBRES_FORMA[f]);
                ImGui::EndDragDropSource();
            }
            siguiente();
        }
        return;
    }
    if (!fs::exists(actual))
        return;
    std::vector<fs::directory_entry> hijos{fs::directory_iterator(actual), fs::directory_iterator()};
    std::sort(hijos.begin(), hijos.end(), [](auto &a, auto &b) {
        return std::make_pair(!a.is_directory(), a.path().filename()) < std::make_pair(!b.is_directory(), b.path().filename());
    });
    fs::path entrar;
    for (auto &h : hijos) {
        if (oculto(h.path()) || !pasa_filtro(h.path().filename().string()))
            continue;
        Tipo t = tipo_de(h);
        std::string stem = h.path().stem().string(), nom = t == T_CARPETA ? h.path().filename().string() : stem;
        bool listo = t == T_MODELO && modelo_listo(h.path());
        ImTextureID tex = listo ? miniatura_modelo(stem) : t == T_IMAGEN ? miniatura_imagen(h.path().string()) : 0;
        if (t == T_PREFAB) {
            std::string m = prefab_modelo(h.path().string());
            if (!m.empty()) tex = miniatura_modelo(m);
        }
        bool arr = false;
        bool doble = cuadro(h.path().string(), t == T_MODELO && !listo ? nom + " (importando)" : nom, t, tex, &arr);
        if (arr) {
            static char buf[MAX_TEXTO];
            snprintf(buf, sizeof(buf), "%s", stem.c_str());
            int idx = t == T_SCRIPT ? script_indice(h.path()) : -1;
            if (t == T_MODELO && listo) ImGui::SetDragDropPayload("MODELO", buf, strlen(buf) + 1);
            else if (t == T_ESCENA) ImGui::SetDragDropPayload("ESCENA", buf, strlen(buf) + 1);
            else if (t == T_PREFAB) {
                static char ruta[512];
                snprintf(ruta, sizeof(ruta), "%s", h.path().string().c_str());
                ImGui::SetDragDropPayload("PREFAB", ruta, strlen(ruta) + 1);
            }
            else if (idx >= 0) ImGui::SetDragDropPayload("COMP", &idx, sizeof(int));
            ImGui::Text("%s", buf);
            ImGui::EndDragDropSource();
        }
        if (ImGui::IsItemHovered() && t == T_PREFAB)
            ImGui::SetTooltip("Prefab: arrástralo a la escena para poner una copia");
        if (ImGui::IsItemHovered() && t == T_SCRIPT)
            ImGui::SetTooltip("Arrástralo a una entidad · doble clic para editarlo%s",
                              script_indice(h.path()) < 0 ? "\n(no compiló: mira la Consola)" : "");
        if (doble) {
            if (t == T_CARPETA) entrar = h.path();
            else if (t == T_ESCENA) cambiar_de_escena(stem);
            else if (t != T_MODELO) abrir_con_sistema(h.path().string());
        }
        if (ImGui::BeginPopupContextItem(h.path().string().c_str())) {
            if (t == T_MODELO && ImGui::MenuItem("Reimportar")) {
                reimportar(h.path());
                miniatura_olvidar(stem);
            }
            if (t == T_ESCENA && ImGui::MenuItem("Abrir")) cambiar_de_escena(stem);
            if (t != T_CARPETA && ImGui::MenuItem("Abrir con el sistema")) abrir_con_sistema(h.path().string());
            if (ImGui::MenuItem("Mostrar en la carpeta")) abrir_con_sistema(h.path().parent_path().string());
            ImGui::EndPopup();
        }
        siguiente();
    }
    if (!entrar.empty())
        actual = entrar;
}

void ventana_proyecto()
{
    ImGui::Begin("Proyecto");
    if (actual.empty() && !en_objetos) {
        const char *prueba = getenv("MOTOR_PRUEBA_CARPETA");   // pruebas sin manos
        actual = ed.proyecto + "/" + (prueba ? prueba : "assets");
        en_objetos = prueba && strcmp(prueba, "objetos") == 0;
    }
    barra();
    ImGui::Separator();
    ImGui::BeginChild("arbol", ImVec2(190, 0), ImGuiChildFlags_ResizeX | ImGuiChildFlags_Borders);
    arbol(ed.proyecto + "/assets", "assets");
    arbol(ed.proyecto + "/escenas", "escenas");
    fs::create_directories(ed.proyecto + "/scripts");
    arbol(ed.proyecto + "/scripts", "scripts");
    ImGuiTreeNodeFlags fl = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_SpanAvailWidth |
                            (en_objetos ? ImGuiTreeNodeFlags_Selected : 0);
    if (ImGui::TreeNodeEx("Objetos 3D", fl)) ImGui::TreePop();
    if (ImGui::IsItemClicked()) en_objetos = true;
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("archivos");
    cuadricula();
    ImGui::EndChild();
    // soltar aquí una entidad de la Jerarquía = prefab nuevo en esta carpeta
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("ENTIDAD")) {
            std::string a = actual.string(), assets = ed.proyecto + "/assets";
            fs::path dir = (!en_objetos && a.rfind(assets, 0) == 0) ? actual : fs::path(assets);
            prefab_crear(*(const int *)pl->Data, dir);
            if (dir != actual) { actual = dir; en_objetos = false; }
        }
        ImGui::EndDragDropTarget();
    }
    ImGui::End();
}
