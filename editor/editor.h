// Estado compartido del editor (ventanas tipo Unity).
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "imgui.h"

extern "C" {
#include "../nucleo/juego.h"
#include "../nucleo/medidor.h"
#include "../nucleo/ganchos.h"
}

struct Editor {
    std::string proyecto;        // carpeta del proyecto (assets/, importado/, escenas/)
    std::string escena_ruta;     // escenas/<nombre>.escena
    Escena escena;
    Juego juego;
    int sel = -1;                // entidad elegida
    bool jugando = false;
    bool pausa = false;
    char *foto = nullptr;        // la escena antes de ▶ (se vuelve a ella al parar)
    bool cambios = false;
    bool vista_psp = true;       // la vista con la forma de la pantalla de la PSP (480×272)
    bool ver_medidor = true;
    bool continuar = false;      // ▶ sigue lo guardado (<proyecto>/partida.bin)
    int herramienta = 0;         // 0 mover, 1 girar, 2 escalar, 3 terreno
    bool gizmo_local = false;    // mover/girar en los ejes del objeto (si no, los del mundo)
    // cámara del editor (órbita)
    float cam_meta[3] = {0, 0.8f, 0};
    float cam_dist = 14, cam_yaw = 0.6f, cam_pitch = 0.75f;
    std::vector<std::string> consola;
    // rectángulo de la vista en píxeles de la ventana
    float vista_x = 0, vista_y = 0, vista_w = 1, vista_h = 1;
    int fb_alto = 1;
    float fb_escala = 1;
};

extern Editor ed;

void log_ed(const char *fmt, ...);
void marcar_cambio();

// vista.cpp
void vista_ventana();                                   // ventana «Escena» (ImGui)
void vista_dibujar_3d(int fb_alto, float escala_fb);     // dibuja la escena en su rectángulo
// paneles.cpp
void ventana_jerarquia();
void ventana_inspector();
void ventana_componentes();
void ventana_medidor();
void ventana_consola();
extern const char *const NOMBRES_FORMA[];
Entidad *crear_forma(int forma, const float p[3]);
// proyecto.cpp
void ventana_proyecto();
void proyecto_revisar();                                 // importa lo nuevo o cambiado
std::vector<std::string> modelos_importados();
bool escena_abrir(const std::string &ruta);
bool escena_guardar_actual();
std::vector<std::string> escenas_del_proyecto();
void cambiar_de_escena(const std::string &nombre);
void escena_nueva(const std::string &nombre);
// scripts.cpp
void scripts_revisar(double ahora);                      // compila y recarga si cambió un .c
std::vector<std::string> script_tipos(const std::filesystem::path &archivo);
int script_indice(const std::filesystem::path &archivo);
void script_nuevo(const std::string &nombre);
void abrir_con_sistema(const std::string &ruta);
// proyecto.cpp (importar)
bool es_modelo(const std::filesystem::path &p);
bool modelo_listo(const std::filesystem::path &p);
void reimportar(const std::filesystem::path &p);
void vista_rayo(float mx, float my, float o[3], float d[3]);   // del ratón a la escena
// terreno.cpp: esculpir y pintar el suelo (herramienta 3)
void ventana_terreno();
void terreno_cuadro();
void terreno_raton(bool encima);
void terreno_dibujar();
bool terreno_tocar(float mx, float my, float p[3]);      // punto del suelo bajo el ratón
bool terreno_deshacer(bool rehacer);                     // false: que deshaga la escena
void terreno_guardar();
void terreno_cerrar();
void adornos_abrir(const std::string &escena);          // matas_ui.cpp
void agua_cargar(const std::string &escena);            // agua_ui.cpp
void agua_escribir();
std::string agua_texto();
void agua_poner_texto(const std::string &t);
void adornos_guardar();
// materiales.cpp
void ventana_materiales();                               // archivos .material: color, capa, luz, movimiento
// miniaturas.cpp
ImTextureID miniatura_modelo(const std::string &nombre);
ImTextureID miniatura_forma(int forma);
ImTextureID miniatura_imagen(const std::string &ruta);
void miniatura_olvidar(const std::string &modelo);
void miniaturas_hacer();                                 // antes de dibujar el cuadro
// gizmo.cpp
void gizmo_empezar_cuadro();
void gizmo_ventana(float x, float y, float w, float h, const float ojo[3], const float meta[3], float fov);
bool gizmo_ocupado();
float gizmo_probar_descomponer();
// prefabs.cpp
std::string prefab_ruta(const std::string &nombre);
void prefabs_refrescar();
void prefab_crear(int i, const std::filesystem::path &dir);
void prefab_aplicar(int i);
void prefab_revertir(int i);
void prefab_poner(const std::string &ruta, const float p[3]);
std::string prefab_modelo(const std::string &ruta);
// proyectos.cpp: crear y abrir proyectos
std::vector<std::string> proyectos_lista();
void proyecto_anotar_reciente();
bool proyecto_abrir(const std::string &carpeta);
std::string proyecto_crear(const std::string &nombre, const std::string &donde);   // "" = bien
bool proyecto_por_cambiar();
void proyecto_relanzar();
void ventana_proyecto_nuevo(bool pedir);
void barra_menu();                                       // menu.cpp
void proyecto_menu();                                    // lo que un proyecto agrega a la barra (juego/editor/*.cpp)
void proyecto_panel();                                   // y a la ventana Medidor
// historial.cpp: deshacer / rehacer
void historial_reiniciar();
void historial_cuadro();
bool historial_puede_deshacer();
bool historial_puede_rehacer();
void historial_deshacer();
void historial_rehacer();
void pruebas_captura(const char *ruta, int fw, int fh);
void pruebas_cuadro(int cuadro);                         // pruebas.cpp
void pruebas_matas(int cuadro);                       
void pruebas_spline(int cuadro);                      
// juego del editor (main.cpp)
void jugar();
void parar();
void exportar_psp();
