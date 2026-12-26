#!/bin/bash
# Exporta un proyecto del motor a la PSP y lo abre en PPSSPP.
# Uso: herramientas/exportar_psp.sh <carpeta_proyecto> <escena_inicial> [--sin-abrir]
set -e
MOTOR="$(cd "$(dirname "$0")/.." && pwd)"
PROY="$(cd "$1" && pwd)"
ESCENA="$2"
SALIDA="$PROY/exportado_psp"
export PSPDEV=~/pspdev PATH=~/pspdev/bin:$PATH

echo "== compilando el motor para la PSP"
mkdir -p "$MOTOR/build/psp"
rsync -a --delete --exclude '*.o' "$MOTOR/nucleo" "$MOTOR/plataforma" "$MOTOR/Makefile.psp" "$MOTOR/build/psp/"
# las reglas propias del juego, si el proyecto las trae
mkdir -p "$MOTOR/build/psp/juego"
if [ -d "$PROY/juego" ]; then
    rsync -a --delete --exclude '*.o' "$PROY/juego/" "$MOTOR/build/psp/juego/"
else
    rm -rf "$MOTOR/build/psp/juego"; mkdir "$MOTOR/build/psp/juego"
fi
# el Makefile no sabe qué .c usa cada .h: si cambió algún .h se compila todo de nuevo
# (con .o viejos las estructuras no coinciden y la PSP lee memoria inválida)
HUELLA="$(cd "$MOTOR" && find nucleo plataforma/psp -name '*.h' -print0 | sort -z | xargs -0 cat | md5sum; find "$PROY/juego" -name '*.h' -print0 2>/dev/null | sort -z | xargs -0r cat | md5sum; echo "$PSP_EXTRA")"
if [ "$HUELLA" != "$(cat "$MOTOR/build/psp/huella_h.txt" 2>/dev/null)" ]; then
    find "$MOTOR/build/psp" -name '*.o' -delete
    echo "$HUELLA" > "$MOTOR/build/psp/huella_h.txt"
fi
# los scripts del proyecto van dentro del EBOOT, con la misma lista que arma el editor
rm -rf "$MOTOR/build/psp/scripts"
mkdir -p "$MOTOR/build/psp/scripts"
cp "$PROY"/scripts/*.h "$MOTOR/build/psp/scripts/" 2>/dev/null || true
TIPOS=""
for f in "$PROY"/scripts/*.c; do
    [ -f "$f" ] || continue
    cp "$f" "$MOTOR/build/psp/scripts/"
    TIPOS="$TIPOS $(grep -oP '^\s*SCRIPT\s*\(\s*\K[A-Za-z_][A-Za-z0-9_]*' "$f" | tr '\n' ' ')"
done
{
    echo '#include "escena.h"'
    n=0; lista=""
    for t in $TIPOS; do echo "extern const TipoComp SCRIPT_$t;"; lista="$lista&SCRIPT_$t, "; n=$((n + 1)); done
    echo "static const TipoComp *const L[] = {${lista}0};"
    echo "void scripts_registrar(void) { comp_poner_scripts(L, $n); }"
} > "$MOTOR/build/psp/scripts/zz_registro.c"
echo "scripts:$TIPOS"
nice -n 19 make -C "$MOTOR/build/psp" -f Makefile.psp TITULO="$(basename "$PROY")" EXTRA="$PSP_EXTRA" -j4 2>&1 | grep -E "error|warning" || true
test -f "$MOTOR/build/psp/EBOOT.PBP"

echo "== copiando escenas y solo los modelos que usan"
if [ -d "$SALIDA" ]; then             # todo menos lo que haya guardado el juego
    find "$SALIDA" -mindepth 1 -maxdepth 1 ! -name '*.bin*' -exec rm -rf {} +
fi
mkdir -p "$SALIDA/escenas" "$SALIDA/importado"
cp "$MOTOR/build/psp/EBOOT.PBP" "$SALIDA/"
cp "$PROY"/escenas/*.escena "$SALIDA/escenas/"
cp "$PROY"/escenas/*.matas "$SALIDA/escenas/" 2>/dev/null || true      # los adornos pintados
cp "$PROY"/escenas/*.agua "$SALIDA/escenas/" 2>/dev/null || true       # y el agua de los ríos
echo "$ESCENA" > "$SALIDA/inicio.txt"
mkdir -p "$SALIDA/datos"
if [ -d "$PROY/datos" ]; then cp -r "$PROY/datos" "$SALIDA/"; fi
total=0
# los de las escenas, y los que un script nombra entre comillas (recursos_modelo)
DE_SCRIPTS=$(grep -ho '"[A-Za-z0-9_]*"' "$PROY"/scripts/*.c 2>/dev/null | tr -d '"' | sort -u |
    while read -r n; do if [ -f "$PROY/importado/$n.mpsp" ]; then echo "$n"; fi; done)
# juego/exportar.sh, si existe, dice qué otros modelos carga el juego por su cuenta (uno por renglón)
EXTRA="$(if [ -f "$PROY/juego/exportar.sh" ]; then bash "$PROY/juego/exportar.sh" "$PROY" "$SALIDA" "$MOTOR"; fi)"
for m in $({ grep -h '^clase ' "$PROY"/escenas/*.matas 2>/dev/null | awk '{print $2}'; grep -h '^ *modelo ' "$PROY"/escenas/*.escena | awk '{print $2}'; grep -hoE ' modelo_[a-z]+=[A-Za-z0-9_]+' "$PROY"/escenas/*.escena | cut -d= -f2; echo "$DE_SCRIPTS"; echo "$EXTRA"; } | sort -u); do
    if [ -f "$PROY/importado/$m.mpsp" ]; then
        cp "$PROY/importado/$m.mpsp" "$SALIDA/importado/"
        total=$((total + $(stat -c %s "$PROY/importado/$m.mpsp")))
    else
        echo "AVISO: falta importado/$m.mpsp"
    fi
done
echo "modelos: $((total / 1024)) KB"
echo "listo: $SALIDA/EBOOT.PBP"
if [ "$3" != "--sin-abrir" ]; then
    flatpak run org.ppsspp.PPSSPP "$SALIDA/EBOOT.PBP" >/dev/null 2>&1 &
fi
