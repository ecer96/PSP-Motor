// Formas del pincel de pintura: las de fábrica se calculan; las del usuario son PNG de assets/pinceles
// (blanco pinta, negro no). Una forma se estampa cada cierto tramo, girada y de tamaño al azar.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "imgui.h"
#include "terreno.h"

static const char *NOMBRES[] = {"Liso", "Mancha", "Salpicado", "Gastado", "Seco"};
static const int FABRICA = 5;

int formas_total() { return FABRICA + (int)terr.pinceles.size(); }
const char *forma_nombre(int f) { return f < FABRICA ? NOMBRES[f] : f < formas_total() ? terr.pinceles[f - FABRICA].nombre.c_str() : "?"; }

static float paso_suave(float a, float b, float v)
{
    float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// Cuánto pinta en (u, v), de -1 a 1 dentro del pincel. s: cuál de todas las variantes.
float forma_peso(int f, float u, float v, unsigned s)
{
    const float r = sqrtf(u * u + v * v), sx = (s % 997) * 3.7f, sz = (s / 997 % 991) * 5.3f;
    if (r >= 1 && f < FABRICA)
        return 0;
    if (f == 0)
        return (1 - r * r) * (1 - r * r);
    if (f == 1)                                 // un borrón de orilla ondulada
        return 1 - paso_suave(0.5f, 0.62f, r + (ruido_suelo(u * 1.7f + sx, v * 1.7f + sz) - 0.5f) * 0.75f);
    if (f == 2) {                               // gotas separadas, menos hacia la orilla
        float w = 0;
        const int a = (int)floorf(u * 3.2f), b = (int)floorf(v * 3.2f);
        for (int i = a - 1; i <= a + 1; i++)
            for (int j = b - 1; j <= b + 1; j++) {
                const float n1 = ruido_suelo(i * 7.13f + sx, j * 7.13f + sz), n2 = ruido_suelo(i * 7.13f + sz + 40, j * 7.13f + sx + 9);
                const float cx = (i + 0.2f + 0.6f * n1) / 3.2f, cy = (j + 0.2f + 0.6f * n2) / 3.2f;
                const float tam = (0.09f + 0.16f * n2) * (sqrtf(cx * cx + cy * cy) < 0.85f ? 1 : 0) * (n1 > 0.36f);
                if (tam > 0) w = fmaxf(w, 1 - paso_suave(tam * 0.7f, tam, hypotf(u - cx, v - cy)));
            }
        return w;
    }
    if (f == 3) {                               // lleno al centro, comido en la orilla
        const float comido = ruido_suelo(u * 4.5f + sx, v * 4.5f + sz);
        return paso_suave(-0.06f, 0.06f, comido - 0.12f - paso_suave(0.35f, 1.0f, r) * 0.75f);
    }
    if (f == 4)                                 // cerdas a lo largo de u
        return paso_suave(0.44f, 0.54f, ruido_suelo(u * 1.1f + sx, v * 6 + sz)) * (1 - paso_suave(0.7f, 1, r));
    if (f >= formas_total() || fabsf(u) >= 1 || fabsf(v) >= 1)
        return 0;
    const Terreno::Imagen &im = terr.pinceles[f - FABRICA];
    const int x = std::min(im.w - 1, (int)((u * 0.5f + 0.5f) * im.w)), y = std::min(im.h - 1, (int)((v * 0.5f + 0.5f) * im.h));
    const unsigned char *c = &im.px[(y * im.w + x) * 4];
    return (c[0] + c[1] + c[2]) / 765.0f * c[3] / 255.0f;
}

// ¿Toca estampar aquí? Un clic estampa uno; arrastrando, uno cada tramo. Deja en c el giro y el tamaño que tocan.
bool forma_estampar(Pincel &c, float x, float z, bool empieza)
{
    static float ux, uz;
    const float dx = x - ux, dz = z - uz, cada = c.radio * (c.forma == 4 ? 0.3f : 0.55f);
    if (!empieza && dx * dx + dz * dz < cada * cada)
        return false;
    c.semilla = (unsigned)rand();
    c.giro = c.girar ? (rand() % 628) * 0.01f : c.forma == 4 && !empieza ? atan2f(dz, dx) : 0;
    c.radio *= 1 + c.varia * ((rand() % 201) * 0.01f - 1);
    ux = x;
    uz = z;
    return true;
}

void formas_ventana()
{
    ImGui::SeparatorText("Forma");
    const float lado = 34;
    const int por_fila = std::max(1, (int)((ImGui::GetContentRegionAvail().x + 6) / (lado + 6)));
    for (int f = 0; f < formas_total(); f++) {
        if (f % por_fila) ImGui::SameLine(0, 6);
        ImGui::PushID(f);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##f", ImVec2(lado, lado))) pin.forma = f;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", forma_nombre(f));
        ImDrawList *d = ImGui::GetWindowDrawList();
        d->AddRectFilled(p, ImVec2(p.x + lado, p.y + lado), IM_COL32(28, 28, 30, 255), 3);
        for (int i = 0; i < 17; i++)
            for (int j = 0; j < 17; j++) {
                const int w = (int)(255 * std::clamp(forma_peso(f, (i - 8) / 8.5f, (j - 8) / 8.5f, 12345), 0.0f, 1.0f));
                if (w > 8) d->AddRectFilled(ImVec2(p.x + i * 2, p.y + j * 2), ImVec2(p.x + i * 2 + 2, p.y + j * 2 + 2), IM_COL32(230, 215, 170, w));
            }
        if (pin.forma == f) d->AddRect(p, ImVec2(p.x + lado, p.y + lado), IM_COL32(66, 150, 250, 255), 3.0f);
        ImGui::PopID();
    }
    if (pin.forma > 0) {
        ImGui::Checkbox("Girar al azar", &pin.girar);
        float v = pin.varia * 100;
        if (ImGui::SliderFloat("Variar tamaño", &v, 0, 60, "%.0f %%")) pin.varia = v / 100;
    }
    ImGui::TextDisabled("Más formas: assets/pinceles/*.png");
}
