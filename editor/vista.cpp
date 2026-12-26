// Ventana «Escena»: dibuja con el mismo motor de la PSP, cámara de órbita, elegir con clic,
// gizmo para mover / girar / escalar (gizmo.cpp), y soltar aquí modelos y componentes.
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "editor.h"
#include "imgui.h"
#include <SDL_opengl.h>

extern "C" {
#include "../plataforma/pc/rend_pc.h"
}

static Mat4 vista_m, proy_m;
static bool arrastrando = false;
static float arr_ini[3], arr_suelo[3], arr_y0;

static void ojo_editor(float ojo[3])
{
    ojo[0] = ed.cam_meta[0] + sinf(ed.cam_yaw) * cosf(ed.cam_pitch) * ed.cam_dist;
    ojo[1] = ed.cam_meta[1] + sinf(ed.cam_pitch) * ed.cam_dist;
    ojo[2] = ed.cam_meta[2] + cosf(ed.cam_yaw) * cosf(ed.cam_pitch) * ed.cam_dist;
}

// Rectángulo de la imagen dentro de la ventana (con la forma de la PSP si se pide).
static void rect_imagen(float &x, float &y, float &w, float &h)
{
    x = ed.vista_x; y = ed.vista_y; w = ed.vista_w; h = ed.vista_h;
    if (ed.vista_psp) {
        float a = (float)PANTALLA_ANCHO / PANTALLA_ALTO;
        if (w / h > a) { float nw = h * a; x += (w - nw) * 0.5f; w = nw; }
        else { float nh = w / a; y += (h - nh) * 0.5f; h = nh; }
    }
}

// Rayo desde la cámara por el punto del ratón.
void vista_rayo(float mx, float my, float o[3], float d[3])
{
    float x, y, w, h;
    rect_imagen(x, y, w, h);
    float nx = (mx - x) / w * 2 - 1, ny = 1 - (my - y) / h * 2;
    // inversa de proyección·vista: se arma con los ejes de la cámara
    const float *v = vista_m.m;
    float der[3] = {v[0], v[4], v[8]}, arr[3] = {v[1], v[5], v[9]}, atras[3] = {v[2], v[6], v[10]};
    float th = 1.0f / proy_m.m[5], tw = 1.0f / proy_m.m[0];
    if (ed.jugando) {
        memcpy(o, ed.juego.cam_ojo, 12);
    } else {
        ojo_editor(o);
    }
    for (int i = 0; i < 3; i++)
        d[i] = der[i] * nx * tw + arr[i] * ny * th - atras[i];
    float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    for (int i = 0; i < 3; i++)
        d[i] /= l;
}

static bool al_suelo(float mx, float my, float altura, float p[3])
{
    float o[3], d[3];
    vista_rayo(mx, my, o, d);
    if (fabsf(d[1]) < 1e-4f)
        return false;
    float t = (altura - o[1]) / d[1];
    if (t < 0)
        return false;
    for (int i = 0; i < 3; i++)
        p[i] = o[i] + d[i] * t;
    return true;
}

// Entidad bajo el ratón: esfera de su modelo (o chica si no tiene). Los suelos, al final.
static int elegir(float mx, float my)
{
    float o[3], d[3];
    vista_rayo(mx, my, o, d);
    int mejor = -1;
    float mejor_t = 1e9f;
    for (int i = 0; i < ed.escena.n; i++) {
        Entidad *e = &ed.escena.ent[i];
        float c[3] = {e->pos[0], e->pos[1] + 0.5f, e->pos[2]}, r = 0.5f;
        if (e->mod) {
            float lc[3], ext = 0;
            for (int k = 0; k < 3; k++) {
                lc[k] = (e->mod->min[k] + e->mod->max[k]) * 0.5f * e->esc[k];
                ext = fmaxf(ext, (e->mod->max[k] - e->mod->min[k]) * 0.5f * e->esc[k]);
            }
            c[0] = e->pos[0] + lc[0]; c[1] = e->pos[1] + lc[1]; c[2] = e->pos[2] + lc[2];
            r = ext * 0.8f;
        } else if (entidad_comp(e, "Forma")) {
            c[1] = e->pos[1] + 0.5f * e->esc[1];
            r = 0.6f * fmaxf(e->esc[0], fmaxf(e->esc[1], e->esc[2]));
        } else if (entidad_comp(e, "Suelo")) {
            continue;
        }
        float oc[3] = {c[0] - o[0], c[1] - o[1], c[2] - o[2]};
        float t = oc[0] * d[0] + oc[1] * d[1] + oc[2] * d[2];
        float dd = oc[0] * oc[0] + oc[1] * oc[1] + oc[2] * oc[2] - t * t;
        if (t > 0 && dd < r * r && t < mejor_t) {
            mejor_t = t;
            mejor = i;
        }
    }
    if (mejor < 0)                                // ¿un suelo?
        for (int i = 0; i < ed.escena.n; i++)
            if (entidad_comp(&ed.escena.ent[i], "Suelo")) {
                float p[3];
                const float *s = (const float *)entidad_comp(&ed.escena.ent[i], "Suelo");
                Entidad *e = &ed.escena.ent[i];
                if (al_suelo(mx, my, e->pos[1], p) && fabsf(p[0] - e->pos[0]) < s[0] * 0.5f &&
                    fabsf(p[2] - e->pos[2]) < s[1] * 0.5f)
                    return i;
            }
    return mejor;
}

static void soltar_aqui()
{
    if (!ImGui::BeginDragDropTarget())
        return;
    ImVec2 m = ImGui::GetMousePos();
    if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("MODELO")) {
        std::string nombre((const char *)pl->Data);
        float p[3] = {0, 0, 0};
        terreno_tocar(m.x, m.y, p);
        Entidad *e = escena_agregar(&ed.escena, nombre.c_str());
        entidad_modelo(e, nombre.c_str());
        e->pos[0] = roundf(p[0] * 4) / 4;
        e->pos[1] = p[1];
        e->pos[2] = roundf(p[2] * 4) / 4;
        ed.sel = ed.escena.n - 1;
        marcar_cambio();
        log_ed("+ %s en (%.2f, %.2f)", nombre.c_str(), e->pos[0], e->pos[2]);
    }
    if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("PREFAB")) {
        float p[3] = {0, 0, 0};
        terreno_tocar(m.x, m.y, p);
        p[0] = roundf(p[0] * 4) / 4;
        p[2] = roundf(p[2] * 4) / 4;
        prefab_poner((const char *)pl->Data, p);
    }
    if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("FORMA")) {
        float p[3] = {0, 0, 0};
        terreno_tocar(m.x, m.y, p);
        p[0] = roundf(p[0] * 4) / 4;
        p[2] = roundf(p[2] * 4) / 4;
        crear_forma(*(const int *)pl->Data, p);
    }
    if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("COMP")) {
        int i = elegir(m.x, m.y);
        if (i < 0)
            i = ed.sel;
        const TipoComp *t = comp_n(*(const int *)pl->Data);
        if (i >= 0 && entidad_agregar_comp(&ed.escena.ent[i], t)) {
            ed.sel = i;
            marcar_cambio();
            log_ed("+ %s a %s", t->nombre, ed.escena.ent[i].nombre);
        }
    }
    ImGui::EndDragDropTarget();
}

// WASD como en Unity: W/S adelante y atrás, A/D a los lados, Q/E baja y sube, Mayús más rápido.
// Con clic derecho apretado vuela hacia donde mira la cámara. Funciona con el ratón sobre la
// ventana Escena o con la ventana elegida.
static void mover_wasd(bool activa)
{
    ImGuiIO &io = ImGui::GetIO();
    if (!activa || io.WantTextInput || io.KeyCtrl || ed.jugando)
        return;
    float ad = (ImGui::IsKeyDown(ImGuiKey_W) ? 1.0f : 0.0f) - (ImGui::IsKeyDown(ImGuiKey_S) ? 1.0f : 0.0f);
    float de = (ImGui::IsKeyDown(ImGuiKey_D) ? 1.0f : 0.0f) - (ImGui::IsKeyDown(ImGuiKey_A) ? 1.0f : 0.0f);
    float su = (ImGui::IsKeyDown(ImGuiKey_E) ? 1.0f : 0.0f) - (ImGui::IsKeyDown(ImGuiKey_Q) ? 1.0f : 0.0f);
    if (ad == 0 && de == 0 && su == 0)
        return;
    float vel = 6.0f * (io.KeyShift ? 3.0f : 1.0f) * io.DeltaTime;
    float cp = cosf(ed.cam_pitch), sp = sinf(ed.cam_pitch);
    bool volar = ImGui::IsMouseDown(ImGuiMouseButton_Right);
    // adelante: hacia donde mira la cámara (en el suelo, o también hacia abajo al volar)
    float fx = -sinf(ed.cam_yaw), fz = -cosf(ed.cam_yaw), fy = 0;
    if (volar) {
        fx *= cp; fz *= cp; fy = -sp;
    }
    float rx = cosf(ed.cam_yaw), rz = -sinf(ed.cam_yaw);
    ed.cam_meta[0] += (fx * ad + rx * de) * vel;
    ed.cam_meta[1] += (fy * ad + su) * vel;
    ed.cam_meta[2] += (fz * ad + rz * de) * vel;
}

static void manejar_raton()
{
    ImGuiIO &io = ImGui::GetIO();
    ImVec2 m = io.MousePos;
    if (ImGui::IsItemHovered()) {
        if (io.MouseWheel != 0)
            ed.cam_dist = fmaxf(1.5f, ed.cam_dist * powf(0.88f, io.MouseWheel));
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
            ed.cam_yaw -= io.MouseDelta.x * 0.008f;
            ed.cam_pitch = fminf(1.5f, fmaxf(0.05f, ed.cam_pitch + io.MouseDelta.y * 0.008f));
        }
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            float k = ed.cam_dist * 0.0018f;
            float cy = cosf(ed.cam_yaw), sy = sinf(ed.cam_yaw);
            ed.cam_meta[0] -= (cy * io.MouseDelta.x - sy * io.MouseDelta.y) * k;
            ed.cam_meta[2] -= (-sy * io.MouseDelta.x - cy * io.MouseDelta.y) * k;
        }
        if (!io.WantTextInput && !ed.jugando) {
            if (ImGui::IsKeyPressed(ImGuiKey_1)) ed.herramienta = 0;
            if (ImGui::IsKeyPressed(ImGuiKey_2)) ed.herramienta = 1;
            if (ImGui::IsKeyPressed(ImGuiKey_3)) ed.herramienta = 2;
            if (ImGui::IsKeyPressed(ImGuiKey_4)) ed.herramienta = 3;
            if (ed.sel >= 0 && ImGui::IsKeyPressed(ImGuiKey_F))
                memcpy(ed.cam_meta, ed.escena.ent[ed.sel].pos, 12);
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ed.jugando && ed.herramienta < 3 && !gizmo_ocupado()) {
            int i = elegir(m.x, m.y);
            ed.sel = i;
            if (i >= 0) {
                Entidad *e = &ed.escena.ent[i];
                arrastrando = true;
                memcpy(arr_ini, e->pos, 12);
                arr_y0 = m.y;
                al_suelo(m.x, m.y, e->pos[1], arr_suelo);
            }
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        arrastrando = false;
    if (gizmo_ocupado() && ImGui::IsMouseDown(ImGuiMouseButton_Left) && !arrastrando)
        return;
    if (arrastrando && ed.sel >= 0 && ed.herramienta == 0 && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.0f)) {
        Entidad *e = &ed.escena.ent[ed.sel];
        if (ed.herramienta == 0) {
            float p[3];
            if (io.KeyShift) {                           // Mayús: sube y baja
                e->pos[1] = arr_ini[1] - (m.y - arr_y0) * ed.cam_dist * 0.002f;
            } else if (al_suelo(m.x, m.y, arr_ini[1], p)) {
                float snap = io.KeyCtrl ? 0.5f : 0.0f;  // Ctrl: de medio en medio metro
                for (int k = 0; k < 3; k += 2) {
                    float v = arr_ini[k] + p[k] - arr_suelo[k];
                    e->pos[k] = snap > 0 ? roundf(v / snap) * snap : v;
                }
            }
        }
        marcar_cambio();
    }
}

void vista_ventana()
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Escena", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImVec2 p = ImGui::GetCursorScreenPos(), t = ImGui::GetContentRegionAvail();
    ed.vista_x = p.x; ed.vista_y = p.y;
    ed.vista_w = fmaxf(t.x, 16); ed.vista_h = fmaxf(t.y, 16);
    // la escena se dibuja aquí, dentro de la lista de dibujo de la ventana (debajo de la barra)
    ImGui::GetWindowDrawList()->AddCallback(
        [](const ImDrawList *, const ImDrawCmd *) {
            // se guarda y se devuelve todo el estado de OpenGL que usa ImGui
            glPushAttrib(GL_ALL_ATTRIB_BITS);
            glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
            glMatrixMode(GL_PROJECTION);
            glPushMatrix();
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();
            vista_dibujar_3d(ed.fb_alto, ed.fb_escala);
            glMatrixMode(GL_PROJECTION);
            glPopMatrix();
            glMatrixMode(GL_MODELVIEW);
            glPopMatrix();
            glPopClientAttrib();
            glPopAttrib();
        },
        nullptr);
    {   // el gizmo antes del botón invisible: ImGuizmo no se activa si el ratón está sobre otro control
        float gx, gy, gw, gh, ojo[3];
        rect_imagen(gx, gy, gw, gh);
        ojo_editor(ojo);
        if (ed.herramienta < 3)
            gizmo_ventana(gx, gy, gw, gh, ojo, ed.cam_meta, ed.juego.cam_fov ? ed.juego.cam_fov : 50);
    }
    if (ed.herramienta < 3 && gizmo_ocupado())          // sobre el gizmo: un hueco sin ID, para que el botón no le gane el ratón
        ImGui::Dummy(ImVec2(ed.vista_w, ed.vista_h));
    else
        ImGui::InvisibleButton("vista", ImVec2(ed.vista_w, ed.vista_h),
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                                   ImGuiButtonFlags_MouseButtonMiddle);
    soltar_aqui();
    mover_wasd(ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                                      ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
               ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows));
    if (getenv("MOTOR_PRUEBA_WASD")) {          // prueba sin manos: aprieta W y luego D
        static int n;
        ImGuiIO &io = ImGui::GetIO();
        n++;
        if (n == 5) ImGui::SetWindowFocus();
        if (n == 10 || n == 50 || n == 90)
            log_ed("cámara en %.2f %.2f %.2f", ed.cam_meta[0], ed.cam_meta[1], ed.cam_meta[2]);
        if (n == 20) io.AddKeyEvent(ImGuiKey_W, true);
        if (n == 45) io.AddKeyEvent(ImGuiKey_W, false);
        if (n == 60) io.AddKeyEvent(ImGuiKey_D, true);
        if (n == 85) io.AddKeyEvent(ImGuiKey_D, false);
    }
    bool encima = ImGui::IsItemHovered();
    manejar_raton();
    if (ed.herramienta == 3)
        terreno_raton(encima);
    // barra de herramientas encima de la vista
    ImGui::SetCursorScreenPos(ImVec2(p.x + 6, p.y + 6));
    const char *hs[] = {"Mover (1)", "Girar (2)", "Escalar (3)", "Terreno (4)"};
    for (int i = 0; i < 4; i++) {
        if (i) ImGui::SameLine();
        if (ImGui::RadioButton(hs[i], ed.herramienta == i))
            ed.herramienta = i;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(ed.gizmo_local ? "Local" : "Global"))
        ed.gizmo_local = !ed.gizmo_local;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Mover y girar con los ejes del objeto (Local) o del mundo (Global)");
    ImGui::SameLine();
    ImGui::TextDisabled("  Ctrl: de a poco · WASD: moverse · Q/E: bajar/subir · clic der: girar · rueda: zoom · clic medio: mover");
    ImGui::End();
    ImGui::PopStyleVar();
}

// Ejes y círculo de la entidad elegida.
static void dibujar_ayudas()
{
    if (ed.sel < 0 || ed.sel >= ed.escena.n || ed.jugando)
        return;
    Entidad *e = &ed.escena.ent[ed.sel];
    Mat4 id = m4_identidad();
    rend_modelo(&id);
    rend_textura(nullptr);
    float L = fmaxf(1.0f, ed.cam_dist * 0.08f), *q = e->pos;
    unsigned c[3] = {rgba(0.5f, 0.1f, 0.1f, 1), rgba(0.15f, 0.5f, 0.15f, 1), rgba(0.15f, 0.25f, 0.5f, 1)};
    Vert *v = (Vert *)rend_temp(6 * sizeof(Vert) + 66 * sizeof(Vert));
    for (int k = 0; k < 3; k++) {
        v[k * 2] = {0, 0, c[k], q[0], q[1] + 0.02f, q[2]};
        v[k * 2 + 1] = {0, 0, c[k], q[0] + (k == 0) * L, q[1] + 0.02f + (k == 1) * L, q[2] + (k == 2) * L};
    }
    rend_triangulos(v, 6, nullptr, 6, R_LINEAS | R_SIN_NIEBLA | R_AMBAS_CARAS);
    float r = 0.6f;
    if (e->mod)
        r = fmaxf(e->mod->max[0] - e->mod->min[0], e->mod->max[2] - e->mod->min[2]) * 0.55f * e->esc[0];
    Vert *a = v + 6;
    unsigned am = rgba(0.5f, 0.45f, 0.1f, 1);
    for (int i = 0; i < 32; i++) {
        float t0 = i * 2 * PI_F / 32, t1 = (i + 1) * 2 * PI_F / 32;
        a[i * 2] = {0, 0, am, q[0] + sinf(t0) * r, q[1] + 0.03f, q[2] + cosf(t0) * r};
        a[i * 2 + 1] = {0, 0, am, q[0] + sinf(t1) * r, q[1] + 0.03f, q[2] + cosf(t1) * r};
    }
    rend_triangulos(a, 64, nullptr, 64, R_LINEAS | R_SIN_NIEBLA | R_AMBAS_CARAS);
}

void vista_dibujar_3d(int fb_alto, float k)
{
    float x, y, w, h;
    rect_imagen(x, y, w, h);
    rend_pc_empezar((int)(x * k), (int)(fb_alto - (y + h) * k), (int)(w * k), (int)(h * k), ed.escena.cielo);
    if (!ed.jugando) {
        ojo_editor(ed.juego.cam_ojo);
        memcpy(ed.juego.cam_meta, ed.cam_meta, 12);
        ed.juego.escena = &ed.escena;
        if (ed.juego.cam_fov == 0)
            ed.juego.cam_fov = 50;
    }
    juego_dibujar(&ed.juego, w / h);
    proy_m = m4_perspectiva(ed.juego.cam_fov, w / h, 0.3f, 200.0f);
    vista_m = m4_mirar(ed.juego.cam_ojo, ed.juego.cam_meta);
    dibujar_ayudas();
    terreno_dibujar();
    if (ed.ver_medidor)
        medidor_dibujar(6, 30);
    rend_pc_terminar();
}
