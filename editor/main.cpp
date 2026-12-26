// Editor del motor PSP: ventana SDL2 + OpenGL + Dear ImGui con ventanas acoplables.
// Uso: motor_editor [carpeta_del_proyecto]   (por omisión ./demo)
#include <SDL.h>
#include <SDL_opengl.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include "terreno.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_opengl2.h"
#include "imgui_impl_sdl2.h"

extern "C" {
#include "../nucleo/plat.h"
}

Editor ed;

void log_ed(const char *fmt, ...)
{
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    ed.consola.push_back(b);
    if (ed.consola.size() > 400)
        ed.consola.erase(ed.consola.begin());
    fprintf(stderr, "%s\n", b);
}

void marcar_cambio()
{
    if (!ed.jugando)
        ed.cambios = true;
}

static std::string adornos_foto, agua_foto;     // con lo que no se había guardado
static std::string jugando_en;                  // la escena que se está jugando (puede cambiar con cambiar_a)

void jugar()
{
    if (ed.jugando)
        return;
    jugando_en = std::filesystem::path(ed.escena_ruta).stem().string();
    free(ed.foto);
    ed.foto = escena_a_texto(&ed.escena);
    adornos_foto = adornos_texto();
    agua_foto = agua_texto();
    char guardada[MAX_TEXTO];
    proyecto_archivo(ed.continuar ? (ed.proyecto + "/partida.bin").c_str() : nullptr);
    if (proyecto_continuar(guardada)) {
        std::string ruta = ed.proyecto + "/escenas/" + guardada + ".escena";
        if (jugando_en != guardada && escena_cargar(&ed.escena, ruta.c_str()) >= 0) {
            matas_abrir(ruta.c_str());
            agua_cargar(ruta);
            jugando_en = guardada;
            ed.sel = -1;
        }
        log_ed("sigue lo guardado en %s", guardada);
    }
    proyecto_escena(jugando_en.c_str(), 1);
    juego_iniciar(&ed.juego, &ed.escena);
    proyecto_colocar(&ed.juego);
    ed.juego.jugando = 1;
    ed.jugando = true;
    ed.pausa = false;
    log_ed("▶ jugando (WASD o flechas = stick, J ✕, K ○, U □, I △, Q/E = L/R, Enter START)");
}

void parar()
{
    if (!ed.jugando)
        return;
    matas_de_texto(adornos_foto.c_str());
    agua_poner_texto(agua_foto);
    escena_de_texto(&ed.escena, ed.foto);       // lo que cambió jugando se pierde, como en Unity
    ed.jugando = false;
    ed.juego.jugando = 0;
    if (ed.sel >= ed.escena.n)
        ed.sel = -1;
    log_ed("■ parado");
}

static Pad pad_teclado(SDL_GameController *mando)
{
    Pad p = {0, 0, 0};
    if (ImGui::GetIO().WantTextInput)
        return p;
    const Uint8 *k = SDL_GetKeyboardState(nullptr);
    if (k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT]) p.sx -= 1;
    if (k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT]) p.sx += 1;
    if (k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP]) p.sy -= 1;
    if (k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]) p.sy += 1;
    struct { int tecla; unsigned b; } m[] = {
        {SDL_SCANCODE_J, B_CRUZ}, {SDL_SCANCODE_K, B_CIRCULO}, {SDL_SCANCODE_U, B_CUADRADO},
        {SDL_SCANCODE_I, B_TRIANGULO}, {SDL_SCANCODE_Q, B_L}, {SDL_SCANCODE_E, B_R},
        {SDL_SCANCODE_RETURN, B_START}, {SDL_SCANCODE_BACKSPACE, B_SELECT},
        {SDL_SCANCODE_LSHIFT, B_CUADRADO}};
    for (auto &x : m)
        if (k[x.tecla])
            p.botones |= x.b;
    if (mando) {
        float lx = SDL_GameControllerGetAxis(mando, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
        float ly = SDL_GameControllerGetAxis(mando, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
        if (lx * lx + ly * ly > 0.04f) {
            p.sx = lx;
            p.sy = ly;
        }
        struct { SDL_GameControllerButton b; unsigned v; } mb[] = {
            {SDL_CONTROLLER_BUTTON_A, B_CRUZ}, {SDL_CONTROLLER_BUTTON_B, B_CIRCULO},
            {SDL_CONTROLLER_BUTTON_X, B_CUADRADO}, {SDL_CONTROLLER_BUTTON_Y, B_TRIANGULO},
            {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, B_L}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, B_R},
            {SDL_CONTROLLER_BUTTON_START, B_START}, {SDL_CONTROLLER_BUTTON_BACK, B_SELECT},
            {SDL_CONTROLLER_BUTTON_DPAD_UP, B_ARRIBA}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, B_ABAJO},
            {SDL_CONTROLLER_BUTTON_DPAD_LEFT, B_IZQ}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, B_DER}};
        for (auto &x : mb)
            if (SDL_GameControllerGetButton(mando, x.b))
                p.botones |= x.v;
    }
    return p;
}

// Acomodo de ventanas como Unity la primera vez (luego se guarda en editor.ini).
static void acomodo_inicial(ImGuiID dock)
{
    static bool hecho = false;
    if (hecho)
        return;
    hecho = true;
    ImGuiDockNode *n = ImGui::DockBuilderGetNode(dock);
    if (n && n->IsSplitNode())
        return;                                    // ya hay acomodo guardado
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->WorkSize);
    ImGuiID centro = dock;
    ImGuiID izq = ImGui::DockBuilderSplitNode(centro, ImGuiDir_Left, 0.17f, nullptr, &centro);
    ImGuiID der = ImGui::DockBuilderSplitNode(centro, ImGuiDir_Right, 0.25f, nullptr, &centro);
    ImGuiID abajo = ImGui::DockBuilderSplitNode(centro, ImGuiDir_Down, 0.30f, nullptr, &centro);
    ImGuiID der_abajo = ImGui::DockBuilderSplitNode(der, ImGuiDir_Down, 0.30f, nullptr, &der);
    ImGuiID izq_abajo = ImGui::DockBuilderSplitNode(izq, ImGuiDir_Down, 0.35f, nullptr, &izq);
    ImGui::DockBuilderDockWindow("Escena", centro);
    ImGui::DockBuilderDockWindow("Jerarquía", izq);
    ImGui::DockBuilderDockWindow("Componentes", izq_abajo);
    ImGui::DockBuilderDockWindow("Inspector", der);
    ImGui::DockBuilderDockWindow("Materiales", der);
    ImGui::DockBuilderDockWindow("Terreno", der);
    ImGui::DockBuilderDockWindow("Medidor", der_abajo);
    ImGui::DockBuilderDockWindow("Proyecto", abajo);
    ImGui::DockBuilderDockWindow("Consola", abajo);
    ImGui::DockBuilderFinish(dock);
}

static void atajos()
{
    ImGuiIO &io = ImGui::GetIO();
    if (io.WantTextInput)
        return;
    if (io.KeyCtrl && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Z))
        io.KeyShift ? historial_rehacer() : historial_deshacer();
    if (io.KeyCtrl && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Y))
        historial_rehacer();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S) && !ed.jugando)
        escena_guardar_actual();
    if (ImGui::IsKeyPressed(ImGuiKey_F5))
        ed.jugando ? parar() : jugar();
    if (ImGui::IsKeyPressed(ImGuiKey_F7) && !ed.jugando)
        exportar_psp();
}

std::string prueba_foto;                        // una prueba pide guardar este cuadro

int main(int argc, char **argv)
{
    ed.proyecto = argc > 1 ? argv[1] : "demo";
    while (ed.proyecto.size() > 1 && ed.proyecto.back() == '/')
        ed.proyecto.pop_back();
    recursos_carpeta(ed.proyecto.c_str());
    escena_iniciar(&ed.escena);

    SDL_SetHint(SDL_HINT_IME_SHOW_UI, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);      // las sombras: cada píxel se oscurece una sola vez
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window *win = SDL_CreateWindow(("Motor PSP — " + ed.proyecto).c_str(), SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED, 1500, 900,
                                       SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_GLContext gl = SDL_GL_CreateContext(win);
    SDL_GL_SetSwapInterval(1);
    SDL_GameController *mando = nullptr;
    for (int i = 0; i < SDL_NumJoysticks() && !mando; i++)
        if (SDL_IsGameController(i))
            mando = SDL_GameControllerOpen(i);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
    static std::string ini = ed.proyecto + "/editor.ini";
    io.IniFilename = getenv("MOTOR_CAPTURA") ? nullptr : ini.c_str();   // las pruebas no tocan tu acomodo
    ImGui::StyleColorsDark();
    {   // letra con acentos y los símbolos ▶ ■
        static ImVector<ImWchar> rangos;
        ImFontGlyphRangesBuilder b;
        b.AddRanges(io.Fonts->GetGlyphRangesDefault());
        b.AddText("▶■×·…→←↑↓áéíóúñÁÉÍÓÚÑüº");
        b.BuildRanges(&rangos);
        const char *letra = "/usr/share/fonts/google-noto/NotoSans-Regular.ttf";
        const char *simbolos = "/usr/share/fonts/google-noto/NotoSansSymbols2-Regular.ttf";
        if (FILE *f = fopen(letra, "rb")) {
            fclose(f);
            io.Fonts->AddFontFromFileTTF(letra, 16.0f, nullptr, rangos.Data);
            ImFontConfig cfg;
            cfg.MergeMode = true;
            if (FILE *g = fopen(simbolos, "rb")) {
                fclose(g);
                static const ImWchar r2[] = {0x25A0, 0x25FF, 0};
                io.Fonts->AddFontFromFileTTF(simbolos, 16.0f, &cfg, r2);
            }
        }
    }
    ImGui_ImplSDL2_InitForOpenGL(win, gl);
    ImGui_ImplOpenGL2_Init();

    proyecto_revisar();
    scripts_revisar(0);                         // los scripts antes de la escena que los usa
    std::string primera = "inicio";                 // la última que se abrió, si la hay
    if (FILE *f = fopen((ed.proyecto + "/ultima_escena.txt").c_str(), "r")) {
        char b[128] = "";
        if (fscanf(f, "%127s", b) == 1 && std::filesystem::exists(ed.proyecto + "/escenas/" + b + ".escena"))
            primera = b;
        fclose(f);
    }
    std::string inicio = ed.proyecto + "/escenas/" + (argc > 2 ? argv[2] : primera) + ".escena";
    if (!escena_abrir(inicio))
        ed.escena_ruta = inicio;

    proyecto_anotar_reciente();
    bool salir = false;
    double antes = plat_segundos();
    const char *captura = getenv("MOTOR_CAPTURA");   // prueba: guarda una imagen y sale
    int cuadro = 0;
    const int cuadros = getenv("MOTOR_PRUEBA_CUADROS") ? atoi(getenv("MOTOR_PRUEBA_CUADROS")) : 90;
    while (!salir) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            if (ev.type == SDL_QUIT)
                salir = true;
            if (ev.type == SDL_CONTROLLERDEVICEADDED && !mando)
                mando = SDL_GameControllerOpen(ev.cdevice.which);
        }
        double ahora = plat_segundos();
        float dt = (float)SDL_min(ahora - antes, 0.1);
        antes = ahora;
        scripts_revisar(ahora);
        static double t_revisar;
        if (ahora - t_revisar > 1.5 && !ed.jugando) {
            t_revisar = ahora;
            proyecto_revisar();
        }
        if (ed.jugando && !ed.pausa) {
            Pad p = pad_teclado(mando);
            juego_actualizar(&ed.juego, &p, dt);
            if (ed.juego.cambiar_a[0]) {
                std::string nombre = ed.juego.cambiar_a, paso = ed.juego.paso;
                std::string destino = ed.proyecto + "/escenas/" + nombre + ".escena";
                ed.juego.cambiar_a[0] = 0;       // jugando se pasa de verdad a la otra escena; al parar (■) se vuelve a la de antes
                if (escena_cargar(&ed.escena, destino.c_str()) >= 0) {
                    matas_abrir(destino.c_str());
                    agua_cargar(destino);
                    proyecto_escena(nombre.c_str(), 0);
                    juego_iniciar(&ed.juego, &ed.escena);
                    juego_llegar(&ed.juego, jugando_en.c_str(), paso.c_str());
                    jugando_en = nombre;
                    ed.juego.jugando = 1;
                    ed.sel = -1;
                    log_ed("escena → %s", destino.c_str());
                } else {
                    log_ed("ERROR: se pidió la escena %s y no existe", destino.c_str());
                }
            }
        }

        // el método de entrada de Fedora (IBus) solo mientras se escribe en un campo de texto;
        // si no, cada W/A/S/D abre su cuadrito de sugerencias
        static bool texto_activo = true;
        if (ImGui::GetIO().WantTextInput != texto_activo) {
            texto_activo = ImGui::GetIO().WantTextInput;
            if (texto_activo) SDL_StartTextInput(); else SDL_StopTextInput();
        }
        ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        gizmo_empezar_cuadro();
        static int cuadros_editor = 0;
        ++cuadros_editor;                       // al abrir: la pestaña Proyecto al frente (no Consola)
        if (cuadros_editor == 3) ImGui::SetWindowFocus("Proyecto");
        if (cuadros_editor == 5) ImGui::SetWindowFocus("Escena");
        ImGuiID dock = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
        acomodo_inicial(dock);
        barra_menu();
        atajos();
        terreno_cuadro();
        vista_ventana();
        ventana_jerarquia();
        ventana_inspector();
        ventana_proyecto();
        ventana_componentes();
        ventana_medidor();
        ventana_materiales();
        ventana_terreno();
        ventana_consola();
        historial_cuadro();
        if (captura) {
            pruebas_cuadro(cuadro);             // pruebas sin manos (editor/pruebas.cpp)
            pruebas_spline(cuadro);
            pruebas_matas(cuadro);
        }
        salir = salir || proyecto_por_cambiar();
        ImGui::Render();

        int fw, fh, ww, wh;
        SDL_GL_GetDrawableSize(win, &fw, &fh);
        SDL_GetWindowSize(win, &ww, &wh);
        ed.fb_alto = fh;
        ed.fb_escala = (float)fw / ww;
        miniaturas_hacer();                     // una por cuadro, en la esquina, antes de borrar
        glViewport(0, 0, fw, fh);
        glClearColor(0.11f, 0.11f, 0.13f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());   // la escena va en un callback
        medidor_cuadro(dt);
        if (!prueba_foto.empty()) {
            pruebas_captura(prueba_foto.c_str(), fw, fh);
            prueba_foto.clear();
        }
        if (captura && ++cuadro == cuadros) {
            pruebas_captura(captura, fw, fh);     // prueba sin manos: guarda lo que se ve y sale
            salir = true;
        }
        SDL_GL_SwapWindow(win);
    }
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    proyecto_relanzar();
    return 0;
}
