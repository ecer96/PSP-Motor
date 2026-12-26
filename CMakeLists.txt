# Editor del motor PSP (en la PC). La PSP se compila aparte con Makefile.psp.
cmake_minimum_required(VERSION 3.16)
project(motor_psp C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

set(IMGUI terceros/imgui)
file(GLOB NUCLEO CONFIGURE_DEPENDS nucleo/*.c nucleo/comps/*.c)
# las reglas propias de un juego (carpeta juego/ del proyecto); sin ella quedan lo de fábrica
if(EXISTS ${CMAKE_SOURCE_DIR}/demo/juego)
  set(JUEGO_DEFECTO ${CMAKE_SOURCE_DIR}/demo/juego)
endif()
set(JUEGO "${JUEGO_DEFECTO}" CACHE PATH "Carpeta juego/ del proyecto, o vacío")
if(JUEGO)
  file(GLOB JUEGO_C CONFIGURE_DEPENDS ${JUEGO}/*.c ${JUEGO}/editor/*.cpp)
endif()
add_executable(motor_editor
  editor/main.cpp editor/menu.cpp editor/proyectos.cpp editor/vista.cpp editor/paneles.cpp editor/proyecto.cpp editor/scripts.cpp editor/proyecto_vista.cpp editor/miniaturas.cpp editor/historial.cpp editor/prefabs.cpp editor/pruebas.cpp editor/gizmo.cpp editor/materiales.cpp editor/terreno.cpp editor/terreno_datos.cpp editor/terreno_ventana.cpp editor/spline.cpp editor/spline_ui.cpp editor/pincel_formas.cpp editor/matas_ui.cpp editor/agua_ui.cpp terceros/ImGuizmo/src/ImGuizmo.cpp
  ${NUCLEO} ${JUEGO_C} plataforma/pc/rend_gl.c plataforma/pc/plat_pc.c
  ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp
  ${IMGUI}/backends/imgui_impl_sdl2.cpp ${IMGUI}/backends/imgui_impl_opengl2.cpp)
target_include_directories(motor_editor PRIVATE nucleo editor ${JUEGO} ${IMGUI} ${IMGUI}/backends terceros/ImGuizmo/src ${SDL2_INCLUDE_DIRS})
target_compile_definitions(motor_editor PRIVATE MOTOR_DIR="${CMAKE_SOURCE_DIR}")
target_compile_options(motor_editor PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wno-missing-field-initializers>)
target_link_libraries(motor_editor PRIVATE ${SDL2_LIBRARIES} OpenGL::GL m ${CMAKE_DL_LIBS})
# los scripts del proyecto (.so) usan las funciones del motor que están en el editor
set_target_properties(motor_editor PROPERTIES ENABLE_EXPORTS ON)
