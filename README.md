# PSP-Motor

Motor de juegos 3D para la PSP con editor para PC, al estilo de Unity: escenas con entidades y componentes,
scripts en C que se recargan solos, ▶ para jugar dentro del editor y exportar a `EBOOT.PBP`.

## Qué trae

- **Editor** (`editor/`): vista 3D con gizmos, inspector, prefabs, materiales, terreno con pinceles, caminos y ríos
  con splines, adornos pintados y un medidor de lo que aguanta la PSP.
- **Núcleo** (`nucleo/`): escenas y componentes, modelos con esqueleto y animaciones, texturas compartidas, luz por bandas
  (toon) y contorno, sol, cielo, niebla y luces de punto, sombras, terreno con relieve, choques, adornos, ríos, lagos y mar.
- **Plataformas** (`plataforma/`): OpenGL en la PC y GU en la PSP.
- **Herramientas** (`herramientas/`): importar modelos (`.gltf .glb .fbx .blend .obj .dae`), terreno y exportar a la PSP.

## Compilar el editor

Hace falta CMake, un compilador de C/C++, SDL2, OpenGL y Python 3 con `numpy` y `Pillow` (para importar modelos).

```bash
git clone https://github.com/ecer96/PSP-Motor.git
cd PSP-Motor
cmake -S . -B build
cmake --build build -j4
./build/motor_editor
```

En el editor: **Archivo → Nuevo proyecto…** copia la plantilla de `recursos/plantilla`.

## Exportar a la PSP

Con [pspdev](https://github.com/pspdev/pspdev) instalado en `~/pspdev`:

```bash
herramientas/exportar_psp.sh <carpeta del proyecto> <escena inicial> --sin-abrir
```

Queda en `<proyecto>/exportado_psp/`. Sin `--sin-abrir` lo abre en PPSSPP (el de Flatpak).

## Un proyecto

```
escenas/     las .escena
assets/      modelos y texturas; se importan solos a importado/
scripts/     componentes propios en C (ver nucleo/motor.h)
juego/       opcional: código propio que se compila con el motor
datos/       opcional: textos y tablas
```

El motor trae un bucle básico, un personaje de ejemplo que camina y una cámara que lo sigue, para probar las escenas. Un
proyecto pone lo suyo en `juego/*.c`: componentes con `juego_componentes()`, lo que lista `nucleo/ganchos.h` (color del
día, tintes de texturas, guardado…) o su propio bucle con las funciones de `nucleo/juego.h`. Los scripts se recargan
solos, pero `juego/` se compila dentro del editor:

```bash
cmake -S . -B build -DJUEGO=/ruta/al/proyecto/juego
```

El botón «Hacerlo terreno» usa las texturas del proyecto: `assets/pinturas/pasto.png` y `assets/suelos/texturas/grano.png`.

## De terceros

[Dear ImGui](https://github.com/ocornut/imgui) y [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo), incluidos en
`terceros/` con sus propias licencias (MIT). Son los commits `59cd7ca` (rama docking) y `5b473bc`, sin cambios.
