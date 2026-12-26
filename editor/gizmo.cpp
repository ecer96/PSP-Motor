// Gizmo como en Unity sobre la entidad elegida: flechas para mover (y cuadritos para mover en
// un plano), anillos para girar, cubitos para escalar. Usa ImGuizmo (terceros/ImGuizmo, MIT).
// Ctrl = de a poquito: 0,5 m, 15° y 0,1 de escala.
#include <cmath>
#include <cstring>

#include "editor.h"
#include "imgui.h"
#include "ImGuizmo.h"

static const float GRAD_A_RAD = 0.017453293f;

// Ángulo más cercano a «antes» (para que 190° no brinque a -170°).
static float cerca_de(float a, float antes)
{
    return a + 360.0f * roundf((antes - a) / 360.0f);
}

// Matriz del motor (T · Ry·Rx·Rz · E) → posición, giro (grados) y escala de la entidad.
static void a_entidad(const float *m, Entidad *e)
{
    float sx = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
    float sy = sqrtf(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]);
    float sz = sqrtf(m[8] * m[8] + m[9] * m[9] + m[10] * m[10]);
    if (sx < 1e-5f || sy < 1e-5f || sz < 1e-5f)
        return;
    float r02 = m[8] / sz, r12 = m[9] / sz, r22 = m[10] / sz;
    float r10 = m[1] / sx, r11 = m[5] / sy;
    float rx = asinf(fmaxf(-1.0f, fminf(1.0f, -r12))) / GRAD_A_RAD;
    float ry = atan2f(r02, r22) / GRAD_A_RAD;
    float rz = atan2f(r10, r11) / GRAD_A_RAD;
    e->pos[0] = m[12];
    e->pos[1] = m[13];
    e->pos[2] = m[14];
    e->rot[0] = cerca_de(rx, e->rot[0]);
    e->rot[1] = cerca_de(ry, e->rot[1]);
    e->rot[2] = cerca_de(rz, e->rot[2]);
    e->esc[0] = sx;
    e->esc[1] = sy;
    e->esc[2] = sz;
}

// Prueba: matriz → entidad → matriz debe dar lo mismo. Devuelve el error más grande.
float gizmo_probar_descomponer()
{
    float peor = 0;
    float casos[][9] = {{1, 2, 3, 10, 35, -20, 1, 2, 0.5f}, {0, 0, 0, 0, 170, 0, 1.5f, 1.5f, 1.5f},
                        {-4, 1, 9, -60, -100, 45, 0.3f, 2, 1}, {5, 0, -2, 0, -84.4f, 0, 16, 1, 16}};
    for (auto &c : casos) {
        Entidad e{};
        memcpy(e.pos, c, 12); memcpy(e.rot, c + 3, 12); memcpy(e.esc, c + 6, 12);
        Mat4 a = entidad_matriz(&e);
        Entidad f{};
        memcpy(f.rot, e.rot, 12);
        a_entidad(a.m, &f);
        Mat4 b = entidad_matriz(&f);
        for (int k = 0; k < 16; k++)
            peor = fmaxf(peor, fabsf(a.m[k] - b.m[k]));
    }
    return peor;
}

void gizmo_empezar_cuadro()
{
    ImGuizmo::BeginFrame();
}

// Dibuja y maneja el gizmo dentro de la ventana Escena. (x, y, w, h) = la imagen 3D.
void gizmo_ventana(float x, float y, float w, float h, const float ojo[3], const float meta[3], float fov)
{
    ImGuizmo::SetDrawlist();
    ImGuizmo::SetRect(x, y, w, h);
    if (ed.sel < 0 || ed.sel >= ed.escena.n || ed.jugando)
        return;
    Entidad *e = &ed.escena.ent[ed.sel];
    Mat4 vista = m4_mirar(ojo, meta);
    Mat4 proy = m4_perspectiva(fov, w / h, 0.3f, 200.0f);
    Mat4 m = entidad_matriz(e);
    ImGuizmo::OPERATION op = ed.herramienta == 0 ? ImGuizmo::TRANSLATE
                           : ed.herramienta == 1 ? ImGuizmo::ROTATE
                                                 : ImGuizmo::SCALE;
    // escalar siempre en los ejes del objeto; mover y girar según el botón Local/Global
    ImGuizmo::MODE modo = (ed.herramienta == 2 || ed.gizmo_local) ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
    float paso = ed.herramienta == 0 ? 0.5f : ed.herramienta == 1 ? 15.0f : 0.1f;
    float snap[3] = {paso, paso, paso};
    bool fino = ImGui::GetIO().KeyCtrl;
    if (ImGuizmo::Manipulate(vista.m, proy.m, op, modo, m.m, nullptr, fino ? snap : nullptr)) {
        a_entidad(m.m, e);
        marcar_cambio();
    }
}

// ¿El ratón está sobre el gizmo o lo está arrastrando? (entonces el clic no elige otra cosa)
bool gizmo_ocupado()
{
    return ImGuizmo::IsOver() || ImGuizmo::IsUsing();
}
