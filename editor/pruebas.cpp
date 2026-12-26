// Lo que cada proyecto puede ponerle al editor desde juego/editor/: menú, panel y pruebas sin manos (con MOTOR_CAPTURA).
// Aquí van vacías.
#include <string>
#include "editor.h"

#define VACIO __attribute__((weak))
VACIO void proyecto_menu() {}
VACIO void proyecto_panel() {}
VACIO void pruebas_captura(const char *, int, int) {}
VACIO void pruebas_cuadro(int) {}
VACIO void pruebas_matas(int) {}
VACIO void pruebas_spline(int) {}
