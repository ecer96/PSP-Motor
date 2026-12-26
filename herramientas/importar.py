"""Importador del motor: .gltf / .glb / .fbx / .blend → .mpsp (el formato del motor).

Uso: python3 -I herramientas/importar.py <entrada> <salida.mpsp> [ajustes.json]

Todo modelo queda igual: una paleta de "huesos" (articulaciones del esqueleto y nodos que
llevan piezas rígidas), mallas que siguen a esos huesos, y animaciones como matrices por cuadro.
Ajustes (opcional, junto al archivo como <archivo>.importar.json):
  {"lado_max": 256, "grupos": {"malla": 1}, "sin_contorno": ["malla"], "fps": 30,
   "anims": ["Quieto", "Correr"], "texturas": {"malla": "ruta/a/color.png"}}
  (rutas de textura relativas al archivo de ajustes)
  Si una malla no trae textura y junto al modelo hay <nombre>_color.png (o <nombre>.png),
  se usa esa, como cuando en Unity sueltas la textura junto al modelo.
  "paleta": 1    = texturas de 8 bits con paleta de 256 colores: la mitad de memoria que 5650;
                   además se recorta la textura a la parte que el modelo usa (piezas sueltas).
  "contorno": 0  = todo el modelo sin contorno de tinta (la mitad de triángulos).
  "luz": "blender" = las bandas de luz del material toon de Blender (sombras menos moradas).
  "materiales": {"*": "edificio"} = archivos .material (ver materiales.py); mandan sobre contorno y luz.
  "personaje": 1 = lo recomendado para un personaje: lado 256, paleta, suave, ciclo, 15 fps (lo que pongas aparte manda).
  "suave": 1     = normales suaves y vértices repetidos soldados (personajes: menos trabajo para la CPU).
  "doble": 1     = se ve por los dos lados (vestidos y pelo de una sola capa).
  "anims_de": "otro.fbx" = además, las animaciones de ese archivo (mismo esqueleto: se emparejan por el nombre del hueso).
  "ciclo": 1     = quita el último cuadro de las animaciones que terminan donde empiezan (sin tirón al repetir).
  "corte": 0.5   = parte los triángulos que cruzan esa altura; con "corte_desde": 0.7, solo los que tienen toda su UV de ahí para abajo.
  grupo 1 = solo con ojos abiertos, 2 = solo con ojos cerrados (parpadeo).
"""
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import materiales  # noqa: E402
from esculpido import Esculpido  # noqa: E402
from gltf_lib import Gltf, local_nodo, muestrear, trs  # noqa: E402
from texturas_imp import cargar_imagen, textura_bytes, textura_paleta  # noqa: E402

PERSONAJE = {"lado_max": 256, "paleta": 1, "suave": 1, "ciclo": 1, "fps": 15}
MAX_TRIS_AVISO = 3000
MAX_IDX = 65535 - 3
MAX_VERT = 4096                   # vértices por trozo: rangos chicos para la GE y para recortar por trozos


def a_gltf(entrada, tmp):
    """Pasa cualquier formato a .gltf separado (lo que lee gltf_lib)."""
    ext = os.path.splitext(entrada)[1].lower()
    salida = os.path.join(tmp, 'modelo.gltf')
    if ext == '.gltf':
        return entrada
    if ext == '.blend':
        expr = ("import bpy; bpy.ops.export_scene.gltf(filepath=%r, export_format='GLTF_SEPARATE', "
                "export_animations=True, export_apply=True)" % salida)
        subprocess.run(['blender', '-b', entrada, '--python-expr', expr], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    else:                                         # .fbx, .glb, .obj, .dae…
        subprocess.run(['assimp', 'export', entrada, salida, '-fgltf2'], check=True,
                       stdout=subprocess.DEVNULL)
    if not os.path.exists(salida):
        raise SystemExit('no se pudo convertir ' + entrada)
    return salida


def mundos(gl, canales=None, t=0.0):
    """Matriz de mundo de cada nodo (en reposo o en el tiempo t de una animación)."""
    padres = gl.padres()
    loc = []
    for i, n in enumerate(gl.g['nodes']):
        if canales is None or 'matrix' in n:
            loc.append(local_nodo(n))
            continue
        vals = {}
        for ruta, defecto in (('translation', [0, 0, 0]), ('rotation', [0, 0, 0, 1]),
                              ('scale', [1, 1, 1])):
            if (i, ruta) in canales:
                ti, vo = canales[(i, ruta)]
                vals[ruta] = muestrear(ti, vo, t, ruta == 'rotation')
            else:
                vals[ruta] = np.array(n.get(ruta, defecto), dtype=np.float64)
        loc.append(trs(vals['translation'], vals['rotation'], vals['scale']))
    cache = {}

    def m(i):
        if i not in cache:
            cache[i] = (m(padres[i]) @ loc[i]) if i in padres else loc[i]
        return cache[i]
    return [m(i) for i in range(len(loc))]


def importar(entrada, salida, ajustes):
    tmp = tempfile.mkdtemp(prefix='mpsp_')
    try:
        ruta = a_gltf(entrada, tmp)
        _importar(Gltf(ruta), ruta, entrada, salida, ajustes)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def soldar(pos, nor, uv, jn, w, idx):
    """Normal suave por posición y un solo vértice por cada (posición, UV) distinto."""
    _, donde = np.unique(np.round(pos, 5), axis=0, return_inverse=True)
    donde = donde.reshape(-1)
    t = idx.reshape(-1, 3)
    cara = np.cross(pos[t[:, 1]] - pos[t[:, 0]], pos[t[:, 2]] - pos[t[:, 0]])     # pesa por su área
    suma = np.zeros((donde.max() + 1, 3))
    for k in range(3):
        np.add.at(suma, donde[t[:, k]], cara)
    largo = np.linalg.norm(suma, axis=1, keepdims=True)
    n = np.where(largo[donde] > 1e-12, suma[donde] / np.maximum(largo[donde], 1e-12), nor)   # láminas dobles: la suya
    _, uno, nuevo = np.unique(np.c_[donde, np.round(uv * 4096)], axis=0, return_index=True, return_inverse=True)
    return pos[uno], n[uno].astype(np.float32), uv[uno], jn[uno], w[uno], nuevo.reshape(-1)[idx]


def cortar(alto, desde, pos, nor, uv, w, idx):
    """Parte los triángulos que cruzan esa altura: así se puede separar en dos (modelo_tramo)."""
    v, sale, hechos = np.c_[pos, nor, uv, w].astype(float).tolist(), [], {}

    def medio(a, b):
        k = (min(a, b), max(a, b))
        if k not in hechos:
            p, q = np.array(v[k[0]]), np.array(v[k[1]])
            m = p + (q - p) * (alto - p[1]) / (q[1] - p[1])
            m[1] = alto
            hechos[k] = len(v)
            v.append(m.tolist())
        return hechos[k]
    for t in idx.reshape(-1, 3).tolist():
        lado = [0 if abs(v[i][1] - alto) < 1e-4 else 1 if v[i][1] > alto else -1 for i in t]
        if min(lado) >= 0 or max(lado) <= 0 or min(v[i][7] for i in t) < desde:
            sale.append(t)
            continue
        for s in (1, -1):                          # el polígono de cada lado, en abanico
            pol = []
            for k in range(3):
                a, b, la, lb = t[k], t[(k + 1) % 3], lado[k], lado[(k + 1) % 3]
                if la * s >= 0:
                    pol.append(a)
                if la * lb < 0:
                    pol.append(medio(a, b))
            sale += [[pol[0], pol[k], pol[k + 1]] for k in range(1, len(pol) - 1)]
    v = np.array(v, np.float32)
    return v[:, :3], v[:, 3:6], v[:, 6:8], v[:, 8:], np.array(sale, np.int64).reshape(-1)


def _importar(gl, ruta, entrada, salida, aj):
    g = gl.g
    lado_max = aj.get('lado_max', 256)
    fps = aj.get('fps', 30)
    nodos = g['nodes']
    primera = {}                                  # materiales que comparten imagen: una sola textura
    for mat in g.get('materials', []):
        bt = mat.get('pbrMetallicRoughness', {}).get('baseColorTexture')
        if bt and 'source' in g['textures'][bt['index']]:
            bt['index'] = primera.setdefault(g['textures'][bt['index']]['source'], bt['index'])
    # paleta de huesos: articulaciones de cada piel, y nodos con malla rígida
    huesos = []                                   # (nodo, ibm)
    mapa_piel = {}
    for si, sk in enumerate(g.get('skins', [])):
        ibm = gl.acc(sk['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1) \
            if 'inverseBindMatrices' in sk else np.tile(np.eye(4), (len(sk['joints']), 1, 1))
        for k, j in enumerate(sk['joints']):
            mapa_piel[(si, k)] = len(huesos)
            huesos.append((j, ibm[k].astype(np.float64)))
    rigido = {}
    for ni, n in enumerate(nodos):
        if 'mesh' in n and 'skin' not in n:
            rigido[ni] = len(huesos)
            huesos.append((ni, np.eye(4)))
    if not huesos:
        raise SystemExit('el archivo no tiene mallas')

    texturas, tex_de = [], {}
    paleta8 = bool(aj.get('paleta', 0))
    escul = Esculpido.de_modelo(entrada)          # lo hecho con el editor de terrenos, si hay
    uvs_de, ajuste_uv = {}, {}                    # por textura del glTF: UV usados y recorte
    if paleta8:
        for malla in g['meshes']:
            for p in malla['primitives']:
                ti = g['materials'][p['material']].get('pbrMetallicRoughness', {}).get(
                    'baseColorTexture', {}).get('index') if 'material' in p else None
                if ti is not None and 'TEXCOORD_0' in p['attributes']:
                    uvs_de.setdefault(ti, []).append(gl.acc(p['attributes']['TEXCOORD_0']))
    mallas = []
    base = os.path.splitext(entrada)[0]
    textura_junto = next((t for t in (base + '_color.png', base + '.png') if os.path.exists(t)), None)
    if textura_junto:
        print('  textura junto al modelo: %s' % os.path.basename(textura_junto))
    for ni, n in enumerate(nodos):
        if 'mesh' not in n:
            continue
        malla = g['meshes'][n['mesh']]
        nombre = malla.get('name') or n.get('name') or 'malla%d' % ni
        for p in malla['primitives']:
            at = p['attributes']
            pos = gl.acc(at['POSITION']).astype(np.float32)
            nv = len(pos)
            nor = gl.acc(at['NORMAL']).astype(np.float32) if 'NORMAL' in at else np.tile([0, 1, 0], (nv, 1)).astype(np.float32)
            uv = gl.acc(at['TEXCOORD_0']).astype(np.float32) if 'TEXCOORD_0' in at else np.zeros((nv, 2), np.float32)
            if escul and 'COLOR_0' not in at:
                pos, nor = escul.mover(pos, nor)
            idx = gl.acc(p['indices']).astype(np.int64) if 'indices' in p else np.arange(nv)
            if 'skin' in n:
                jn = gl.acc(at['JOINTS_0']).astype(np.int64)
                jn = np.vectorize(lambda k: mapa_piel[(n['skin'], k)])(jn).astype(np.uint8)
                w = gl.acc(at['WEIGHTS_0']).astype(np.float32)
                w = w / np.maximum(w.sum(1, keepdims=True), 1e-6)
                fijo = -1
            else:
                fijo = rigido[ni]
                jn = np.zeros((nv, 4), np.uint8)
                jn[:, 0] = fijo
                w = np.zeros((nv, 4), np.float32)
                w[:, 0] = 1
            if aj.get('suave'):
                pos, nor, uv, jn, w, idx = soldar(pos, nor, uv, jn, w, idx)
            mat = g['materials'][p['material']] if 'material' in p else {}
            pbr = mat.get('pbrMetallicRoughness', {})
            color = list(pbr.get('baseColorFactor', [1, 1, 1, 1]))
            tex, alfa = -1, mat.get('alphaMode', 'OPAQUE') != 'OPAQUE'
            forzada = aj.get('texturas', {}).get(nombre)
            if forzada:
                if forzada not in tex_de:
                    img = Image.open(os.path.join(aj.get('_dir', '.'), forzada))
                    b, a = textura_paleta(img, lado_max, [np.array([[0, 0], [1, 1]])])[:2] if paleta8 \
                        else textura_bytes(img, lado_max)
                    tex_de[forzada] = (len(texturas), a)
                    texturas.append(b)
                tex, a = tex_de[forzada]
                alfa = alfa or a
                color = [1, 1, 1, color[3]]
            elif 'baseColorTexture' in pbr:
                ti = pbr['baseColorTexture']['index']
                if ti not in tex_de:
                    img = cargar_imagen(gl, ruta, entrada, ti)
                    tex_de[ti] = (-1, False)
                    if img is not None:
                        if escul and mat.get('name') == 'suelo':
                            img = escul.pintar(img, *escul.cuadro(gl, ti))
                        if paleta8 and ti in uvs_de:
                            b, a, ajuste_uv[ti] = textura_paleta(img, lado_max, uvs_de[ti])
                        else:
                            b, a = textura_bytes(img, lado_max)
                        tex_de[ti] = (len(texturas), a)
                        texturas.append(b)
                tex, a = tex_de[ti]
                if ti in ajuste_uv:
                    u0, v0, eu, ev = ajuste_uv[ti]
                    uv = ((uv - [u0, v0]) * [eu, ev]).astype(np.float32)
                alfa = alfa or a
            elif textura_junto:
                if textura_junto not in tex_de:
                    b, a = textura_bytes(Image.open(textura_junto), lado_max)
                    tex_de[textura_junto] = (len(texturas), a)
                    texturas.append(b)
                tex, a = tex_de[textura_junto]
                alfa = alfa or a
                color = [1, 1, 1, color[3]]
            grupo = aj.get('grupos', {}).get(nombre, 0)
            contorno = 0 if (alfa or not aj.get('contorno', 1) or nombre in aj.get('sin_contorno', [])) else 1
            flags = contorno | (2 if alfa else 0) | (4 if aj.get('luz') == 'blender' else 0)
            mover = None
            mt = materiales.buscar(aj, mat.get('name', ''))
            if mt:
                flags = materiales.banderas(mt) | (2 if alfa else 0)
                color = [a * b for a, b in zip(color, mt['color'])]
                mover = mt['mover'] if flags & 64 else None
            flags |= 256 if aj.get('doble') else 0
            if 'COLOR_0' in at and fijo >= 0:      # color por vértice: va en los pesos, que lo rígido no usa
                cv = gl.acc(at['COLOR_0']).astype(np.float32)
                w = np.c_[cv, np.ones(nv, np.float32)] if cv.shape[1] == 3 else cv
                flags |= 32
            if aj.get('corte') and fijo >= 0:
                pos, nor, uv, w, idx = cortar(aj['corte'], aj.get('corte_desde', -1e9), pos, nor, uv, w, idx)
                jn = np.repeat(jn[:1], len(pos), 0)
            mallas.append((nombre, tex, flags, grupo, color, fijo, pos, nor, uv, jn, w, idx, mover))

    # reposo y animaciones: paleta = mundo(nodo) · inversa de bind
    def paleta(mw):
        return [mw[nodo] @ ibm for nodo, ibm in huesos]
    reposo = paleta(mundos(gl))
    anims = []
    quiero = aj.get('anims')
    listas = [(g.get('animations', []), gl, None)]
    if aj.get('anims_de'):
        with tempfile.TemporaryDirectory(prefix='anims_') as t:
            otro = Gltf(a_gltf(os.path.join(aj.get('_dir', '.'), aj['anims_de']), t))
        aqui = {n.get('name'): i for i, n in enumerate(nodos)}
        listas.append((otro.g.get('animations', []), otro, {i: aqui.get(n.get('name')) for i, n in enumerate(otro.g['nodes'])}))
    for a, de, pasa in [(a, de, pasa) for lista, de, pasa in listas for a in lista]:
        if quiero is not None and a.get('name') not in quiero:
            continue
        canales = {}
        for c in a['channels']:
            s = a['samplers'][c['sampler']]
            nodo = pasa.get(c['target']['node']) if pasa else c['target']['node']
            if nodo is not None:
                canales[(nodo, c['target']['path'])] = (
                    de.acc(s['input']).astype(np.float64), de.acc(s['output']).astype(np.float64))
        fin = max(float(v[0].max()) for v in canales.values()) if canales else 0
        cuadros = max(2, int(round(fin * fps)) + 1)
        ritmo = fps
        if aj.get('ciclo') and fin > 0:            # cuadros exactos de principio a fin
            ritmo = (cuadros - 1) / fin
        mats = [paleta(mundos(gl, canales, f / ritmo)) for f in range(cuadros)]
        if aj.get('ciclo') and cuadros > 2 and np.abs(np.array(mats[0]) - np.array(mats[-1])).max() < 0.02:
            mats.pop()
            cuadros -= 1
        anims.append((a.get('name', 'anim%d' % len(anims)), cuadros, ritmo, mats))

    # caja en reposo
    todo = []
    for (_, _, _, _, _, fijo, pos, _, _, jn, w, _, _) in mallas:
        p4 = np.c_[pos, np.ones(len(pos))]
        pr = np.array(reposo)
        if fijo >= 0:                              # sus pesos pueden traer color
            w = np.eye(4)[np.zeros(len(pos), int)]
        sk = sum(w[:, k:k + 1] * np.einsum('nij,nj->ni', pr[jn[:, k]], p4) for k in range(4))
        todo.append(sk[:, :3])
    todo = np.concatenate(todo)
    mn, mx = todo.min(0), todo.max(0)

    out = bytearray(b'MPS1')
    out += struct.pack('<I', len(texturas))
    for t in texturas:
        out += t
    out += struct.pack('<I', len(huesos))
    for nodo, _ in huesos:
        out += nodos[nodo].get('name', 'hueso')[:31].encode('utf-8', 'ignore').ljust(32, b'\0')
    for m in reposo:
        out += struct.pack('<12f', *m[:3, :].reshape(-1))
    partes = []
    for (nombre, tex, flags, grupo, color, fijo, pos, nor, uv, jn, w, idx, mover) in mallas:
        # parte en trozos de MAX_VERT vértices y menos de 65535 índices (la GPU cuenta en 16 bits)
        tris = idx.reshape(-1, 3)
        while len(tris):
            usados, corte = {}, 0
            for corte, t in enumerate(tris):
                for v in t:
                    usados.setdefault(int(v), len(usados))
                if len(usados) > MAX_VERT - 3 or (corte + 1) * 3 >= MAX_IDX:
                    corte += 1
                    break
            else:
                corte = len(tris)
            trozo, tris = tris[:corte], tris[corte:]
            orden = np.array(sorted(usados, key=usados.get))[:max(usados.values()) + 1]
            nuevo = {v: k for k, v in enumerate(orden)}
            ii = np.vectorize(nuevo.get)(trozo).reshape(-1).astype('<u2')
            partes.append((nombre, tex, flags, grupo, color, fijo, pos[orden], nor[orden],
                           uv[orden], jn[orden], w[orden], ii, mover))
    out += struct.pack('<I', len(partes))
    ntris = 0
    for (nombre, tex, flags, grupo, color, fijo, pos, nor, uv, jn, w, ii, mover) in partes:
        out += nombre[:31].encode('utf-8', 'ignore').ljust(32, b'\0')
        c = [max(0, min(255, int(round(v * 255)))) for v in color]
        out += struct.pack('<iIIIiII', tex, flags, grupo, c[0] | c[1] << 8 | c[2] << 16 | c[3] << 24,
                           fijo, len(pos), len(ii))
        v = np.zeros(len(pos), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('uv', '<f4', 2),
                                      ('j', 'u1', 4), ('w', '<f4', 4)])
        v['p'], v['n'], v['uv'], v['j'], v['w'] = pos, nor, uv, jn, w
        out += v.tobytes()
        out += ii.tobytes()
        if len(ii) % 2:
            out += b'\0\0'
        if mover:
            out += struct.pack('<2f', *mover)
        ntris += len(ii) // 3
    out += struct.pack('<6f', *mn, *mx)
    out += struct.pack('<I', len(anims))
    for nombre, cuadros, ritmo, mats in anims:
        out += nombre[:31].encode('utf-8', 'ignore').ljust(32, b'\0')
        out += struct.pack('<If', cuadros, ritmo)
        for pal in mats:
            for m in pal:
                out += struct.pack('<12f', *m[:3, :].reshape(-1))
    tmp = f'{salida}.{os.getpid()}.tmp'            # de un golpe: nadie lee un archivo a medias
    with open(tmp, 'wb') as f:
        f.write(bytes(out))
    os.replace(tmp, salida)
    print(f'{os.path.basename(salida)}: {ntris} tris, {len(partes)} mallas, {len(huesos)} huesos, '
          f'{len(anims)} anims, {len(texturas)} texturas, {len(out) // 1024} KB')
    if ntris > MAX_TRIS_AVISO:
        print(f'  AVISO: {ntris} triángulos es mucho para la PSP (recomendado < {MAX_TRIS_AVISO})')


if __name__ == '__main__':
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    ent = sys.argv[1]
    aj_ruta = sys.argv[3] if len(sys.argv) > 3 else ent + '.importar.json'
    aj = json.load(open(aj_ruta)) if os.path.isfile(aj_ruta) else {}
    if aj.get('personaje'):
        aj = {**PERSONAJE, **aj}
    aj['_dir'] = os.path.dirname(os.path.abspath(aj_ruta))
    importar(ent, sys.argv[2], aj)
