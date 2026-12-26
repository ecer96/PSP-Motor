"""Archivos .material del motor (assets/materiales/<nombre>.material): texto «clave valor».

  capa opaca | mezcla | multiplicar | agua | invisible   cómo se pinta (agua: transparente, al final, marca el nivel;
                                               invisible: no se ve, solo estorba el paso)
  luz unity | blender | ninguna                bandas de luz toon (multiplicar y agua no llevan)
  contorno 0 | 1                               línea de tinta alrededor (dobla los triángulos)
  caras 1 | 2                                  2 = se ve por los dos lados (pasto, telas)
  color r g b a                                tinte, de 0 a 1
  mover u v                                    vueltas de textura por segundo (agua, lava, cascadas)

En el .importar.json del modelo: {"materiales": {"<material del glTF>": "<nombre>", "*": "<para los demás>"}}
"""
import os

CAPAS = {'opaca': 0, 'mezcla': 2, 'multiplicar': 8, 'agua': 2 | 16, 'invisible': 512}


def leer(ruta):
    m = {'capa': 'opaca', 'luz': 'unity', 'contorno': 1, 'caras': 1, 'color': [1.0, 1.0, 1.0, 1.0], 'mover': [0.0, 0.0]}
    for linea in open(ruta, encoding='utf-8'):
        p = linea.split('#')[0].split()
        if not p:
            continue
        if p[0] not in m:
            raise SystemExit(f'{os.path.basename(ruta)}: no conozco «{p[0]}»')
        if p[0] in ('color', 'mover'):
            m[p[0]] = [float(v) for v in p[1:]]
        else:
            m[p[0]] = int(p[1]) if p[0] in ('contorno', 'caras') else p[1]
    if m['capa'] not in CAPAS:
        raise SystemExit(f'{os.path.basename(ruta)}: capa «{m["capa"]}» no existe ({", ".join(CAPAS)})')
    return m


def buscar(aj, nombre_gltf):
    """El material que le toca a un material del glTF, o None si el modelo no usa .material."""
    tabla = aj.get('materiales', {})
    n = tabla.get(nombre_gltf, tabla.get('*'))
    if not n:
        return None
    d = aj.get('_dir', '.')
    while True:                                    # assets/materiales, subiendo desde el modelo
        r = os.path.join(d, 'materiales', n + '.material')
        if os.path.isfile(r):
            return leer(r)
        if os.path.dirname(d) == d:
            raise SystemExit(f'no encontré materiales/{n}.material')
        d = os.path.dirname(d)


def banderas(m):
    f = CAPAS[m['capa']]
    if m['capa'] == 'opaca' and m['contorno']:
        f |= 1
    if m['luz'] == 'blender':
        f |= 4
    if m['luz'] == 'ninguna':
        f |= 128
    if m['caras'] == 2:
        f |= 256
    if any(m['mover']):
        f |= 64
    return f
