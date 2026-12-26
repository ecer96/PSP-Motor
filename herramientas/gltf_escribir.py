"""Escribe modelos .gltf sencillos para el motor (los usan los generadores de suelos y piezas)."""
import json
import os

import numpy as np


def escribir(carpeta, nombre, nodos, materiales):
    """nodos: [(malla, [(material del glTF, imagen o None, vértices, índices)])], cada trozo se recorta aparte.
    vértices: n × 8 (posición, normal, uv) o n × 12 (y además color rgba).
    materiales: la tabla del .importar.json (qué .material usa cada material del glTF)."""
    buf, acc, vis, mallas, mats, tex, imgs = bytearray(), [], [], [], [], [], []

    def pon(a, tipo, comp):
        vis.append({'buffer': 0, 'byteOffset': len(buf), 'byteLength': a.nbytes})
        buf.extend(a.tobytes())
        acc.append({'bufferView': len(vis) - 1, 'componentType': comp, 'count': len(a), 'type': tipo})
        return len(acc) - 1
    indice = {}
    for malla, trozos in nodos:
        prims = []
        for material, imagen, v, t in trozos:
            if (material, imagen) not in indice:
                indice[(material, imagen)] = len(mats)
                m = {'name': material, 'pbrMetallicRoughness': {}}
                if imagen:
                    if {'uri': imagen} not in imgs:
                        imgs.append({'uri': imagen})
                        tex.append({'source': len(imgs) - 1})
                    m['pbrMetallicRoughness']['baseColorTexture'] = {'index': imgs.index({'uri': imagen})}
                mats.append(m)
            v = np.asarray(v, '<f4')
            at = {'POSITION': pon(v[:, :3].copy(), 'VEC3', 5126), 'NORMAL': pon(v[:, 3:6].copy(), 'VEC3', 5126),
                  'TEXCOORD_0': pon(v[:, 6:8].copy(), 'VEC2', 5126)}
            acc[at['POSITION']].update(min=v[:, :3].min(0).tolist(), max=v[:, :3].max(0).tolist())
            if v.shape[1] == 12:
                at['COLOR_0'] = pon(v[:, 8:].copy(), 'VEC4', 5126)
            prims.append({'attributes': at, 'indices': pon(np.asarray(t, '<u4').reshape(-1), 'SCALAR', 5125),
                          'material': indice[(material, imagen)]})
        mallas.append({'name': malla, 'primitives': prims})
    g = {'asset': {'version': '2.0', 'generator': 'motor-psp'}, 'scene': 0, 'scenes': [{'nodes': list(range(len(mallas)))}],
         'nodes': [{'name': m['name'], 'mesh': i} for i, m in enumerate(mallas)], 'meshes': mallas, 'materials': mats,
         'accessors': acc, 'bufferViews': vis, 'buffers': [{'uri': nombre + '.bin', 'byteLength': len(buf)}]}
    if imgs:
        g.update(textures=tex, images=imgs)
    open(os.path.join(carpeta, nombre + '.bin'), 'wb').write(bytes(buf))
    json.dump({'lado_max': 512, 'paleta': 1, 'materiales': materiales},
              open(os.path.join(carpeta, nombre + '.gltf.importar.json'), 'w'))
    json.dump(g, open(os.path.join(carpeta, nombre + '.gltf'), 'w'))
