// Miniaturas de la ventana Proyecto (como las de Unity): cada modelo y cada objeto 3D se
// dibuja una vez con el mismo motor en un cuadro de 128 × 128 y se guarda como textura.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "editor.h"
#include "imgui.h"
#include <SDL_opengl.h>

extern "C" {
#include "../plataforma/pc/rend_pc.h"
}

static const int LADO = 128;
static std::map<std::string, GLuint> hechas;     // "m:<modelo>" o "f:<forma>"
static std::vector<std::string> pendientes;
static std::vector<std::string> pendientes_imagen;

static GLuint pedir(const std::string &clave)
{
    auto it = hechas.find(clave);
    if (it != hechas.end())
        return it->second;
    if (std::find(pendientes.begin(), pendientes.end(), clave) == pendientes.end())
        pendientes.push_back(clave);
    return 0;
}

ImTextureID miniatura_modelo(const std::string &nombre) { return (ImTextureID)pedir("m:" + nombre); }
ImTextureID miniatura_forma(int forma) { return (ImTextureID)pedir("f:" + std::to_string(forma)); }

static GLuint subir(const unsigned char *px)
{
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, LADO, LADO, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    return tex;
}

// Imagen (png/jpg): se achica una vez con PIL a importado/miniaturas/ y se carga de ahí.
ImTextureID miniatura_imagen(const std::string &ruta)
{
    std::string clave = "i:" + ruta;
    auto it = hechas.find(clave);
    if (it != hechas.end())
        return (ImTextureID)it->second;
    std::string dir = ed.proyecto + "/importado/miniaturas";
    std::string raw = dir + "/" + std::to_string(std::hash<std::string>{}(ruta)) + ".rgba";
    FILE *f = fopen(raw.c_str(), "rb");
    if (f) {
        std::vector<unsigned char> px(LADO * LADO * 4);
        bool ok = fread(px.data(), 1, px.size(), f) == px.size();
        fclose(f);
        hechas[clave] = ok ? subir(px.data()) : 0;
        return (ImTextureID)hechas[clave];
    }
    hechas[clave] = 0;                            // mientras: el ícono
    std::string cmd = "mkdir -p '" + dir + "' && python3 -I -c \"import sys; from PIL import Image; "
                      "i = Image.open(sys.argv[1]).convert('RGBA'); i.thumbnail((128, 128)); "
                      "c = Image.new('RGBA', (128, 128), (51, 54, 59, 255)); "
                      "c.paste(i, ((128 - i.width) // 2, (128 - i.height) // 2), i); "
                      "open(sys.argv[2] + '.tmp', 'wb').write(c.tobytes())\" '" + ruta + "' '" + raw +
                      "' && mv '" + raw + ".tmp' '" + raw + "' &";
    if (system(cmd.c_str()) != 0)
        return 0;
    pendientes_imagen.push_back(clave);
    return 0;
}

// Las imágenes que se estaban achicando: si ya está el archivo, se cargan.
static void revisar_imagenes()
{
    for (size_t i = 0; i < pendientes_imagen.size(); i++) {
        std::string clave = pendientes_imagen[i];
        hechas.erase(clave);
        std::string ruta = clave.substr(2);
        std::string raw = ed.proyecto + "/importado/miniaturas/" + std::to_string(std::hash<std::string>{}(ruta)) + ".rgba";
        if (FILE *f = fopen(raw.c_str(), "rb")) {
            fclose(f);
            miniatura_imagen(ruta);
            pendientes_imagen.erase(pendientes_imagen.begin() + i);
            return;
        }
        hechas[clave] = 0;
    }
}

void miniatura_olvidar(const std::string &modelo)
{
    auto it = hechas.find("m:" + modelo);
    if (it == hechas.end())
        return;
    glDeleteTextures(1, &it->second);
    hechas.erase(it);
}

// Cámara de 3/4 que encuadra una caja (centro c, radio r).
static void camara(const float c[3], float r)
{
    float yaw = -0.65f, pitch = 0.42f, dist = r * 2.7f;
    float ojo[3] = {c[0] + sinf(yaw) * cosf(pitch) * dist, c[1] + sinf(pitch) * dist,
                    c[2] + cosf(yaw) * cosf(pitch) * dist};
    Mat4 v = m4_mirar(ojo, c), p = m4_perspectiva(35, 1, r * 0.05f, r * 10);
    rend_camara(&v, &p);
    rend_niebla(1e5f, 2e5f, rgba(0, 0, 0, 1));    // sin niebla
}

static bool dibujar(const std::string &clave)
{
    if (clave[0] == 'm') {
        std::string ruta = ed.proyecto + "/importado/" + clave.substr(2) + ".mpsp";
        Modelo *m = modelo_cargar(ruta.c_str());
        if (!m)
            return false;
        Pose pose;
        pose_iniciar(&pose);                     // su pose quieta
        Mat4 id = m4_identidad();
        float mn[3], mx[3];
        memcpy(mn, m->min, 12);
        memcpy(mx, m->max, 12);
        if (m->nanims && m->nhuesos > 1) {       // con esqueleto: la caja de la piel en esa pose
            bool primero = true;
            for (int i = 0; i < m->nmallas; i++) {
                const MallaMod *ms = &m->malla[i];
                if (ms->grupo >= 2)                  // ojos cerrados y piezas que se esconden
                    continue;
                for (int v = 0; v < ms->nv; v++) {
                    const VertMod *o = &ms->v[v];
                    int kmax = 0;                    // el hueso que más lo mueve
                    for (int k = 1; k < 4; k++)
                        if (o->w[k] > o->w[kmax]) kmax = k;
                    int h = ms->fijo >= 0 ? ms->fijo : o->j[kmax];
                    float q[3];
                    modelo_punto(m, &pose, &id, h, o->p, q);
                    for (int k = 0; k < 3; k++) {
                        if (primero || q[k] < mn[k]) mn[k] = q[k];
                        if (primero || q[k] > mx[k]) mx[k] = q[k];
                    }
                    primero = false;
                }
            }
        }
        float c[3], r = 0;
        for (int k = 0; k < 3; k++) {
            c[k] = (mn[k] + mx[k]) * 0.5f;
            r += (mx[k] - mn[k]) * (mx[k] - mn[k]) * 0.25f;
        }
        camara(c, fmaxf(sqrtf(r), 0.05f));
        modelo_dibujar(m, m->nanims ? &pose : nullptr, &id, 0);
        modelo_liberar(m);
        return true;
    }
    const TipoComp *t = comp_buscar("Forma");
    Entidad e;
    memset(&e, 0, sizeof(e));
    e.esc[0] = e.esc[1] = e.esc[2] = 1;
    std::vector<char> d(t->tam);
    t->defecto(d.data());
    for (int f = 0; f < t->ncampos; f++)
        if (strcmp(t->campos[f].nombre, "forma") == 0)
            *(int *)(d.data() + t->campos[f].offset) = std::stoi(clave.substr(2));
    float c[3] = {0, 0.5f, 0};
    camara(c, 0.95f);
    t->dibujar(&e, d.data(), nullptr);
    return true;
}

// Cada cuadro, antes de dibujar el editor: hace una miniatura pendiente en la esquina del
// framebuffer, la lee y la pasa a textura (el editor borra la pantalla después).
void miniaturas_hacer()
{
    static int k;
    if (++k % 20 == 0)
        revisar_imagenes();
    if (pendientes.empty())
        return;
    std::string clave = pendientes.front();
    pendientes.erase(pendientes.begin());
    const float fondo[3] = {0.20f, 0.21f, 0.23f};
    rend_pc_empezar(0, 0, LADO, LADO, fondo);
    bool ok = dibujar(clave);
    rend_pc_terminar();
    std::vector<unsigned char> px(LADO * LADO * 4), al_derecho(LADO * LADO * 4);
    glReadPixels(0, 0, LADO, LADO, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < LADO; y++)                // OpenGL lee de abajo hacia arriba
        memcpy(&al_derecho[y * LADO * 4], &px[(LADO - 1 - y) * LADO * 4], LADO * 4);
    for (int i = 0; i < LADO * LADO; i++)
        al_derecho[i * 4 + 3] = 255;
    hechas[clave] = ok ? subir(al_derecho.data()) : 0;   // 0 = no se pudo (queda el ícono)
}
