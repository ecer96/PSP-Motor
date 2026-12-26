"""Lectura mínima de glTF (el que saca `assimp export`) y utilidades PSP."""
import json
import os
import struct

import numpy as np
from PIL import Image

TIPOS = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16,
         5125: np.uint32, 5126: np.float32}
COMPS = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}


class Gltf:
    def __init__(self, ruta):
        self.g = json.load(open(ruta))
        base = os.path.dirname(ruta)
        self.bufs = [open(os.path.join(base, b['uri']), 'rb').read() for b in self.g['buffers']]

    def acc(self, i):
        a = self.g['accessors'][i]
        v = self.g['bufferViews'][a['bufferView']]
        t = TIPOS[a['componentType']]
        n = COMPS[a['type']]
        off = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        paso = v.get('byteStride', 0) or np.dtype(t).itemsize * n
        datos = self.bufs[v['buffer']]
        if paso == np.dtype(t).itemsize * n:
            arr = np.frombuffer(datos, t, a['count'] * n, off)
        else:
            arr = np.stack([np.frombuffer(datos, t, n, off + k * paso) for k in range(a['count'])])
        return arr.reshape(a['count'], n) if n > 1 else arr.copy()

    def nodo(self, nombre):
        for i, n in enumerate(self.g['nodes']):
            if n.get('name') == nombre:
                return i
        raise KeyError(nombre)

    def padres(self):
        p = {}
        for i, n in enumerate(self.g['nodes']):
            for c in n.get('children', []):
                p[c] = i
        return p


# --- matemáticas ---------------------------------------------------------
def quat_mat(q):
    x, y, z, w = q
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def trs(t, r, s):
    m = np.eye(4)
    m[:3, :3] = quat_mat(r) * np.asarray(s)[None, :]
    m[:3, 3] = t
    return m


def local_nodo(n):
    if 'matrix' in n:
        return np.array(n['matrix']).reshape(4, 4).T
    return trs(n.get('translation', [0, 0, 0]), n.get('rotation', [0, 0, 0, 1]),
               n.get('scale', [1, 1, 1]))


def slerp(a, b, t):
    d = np.dot(a, b)
    if d < 0:
        b, d = -b, -d
    if d > 0.9995:
        r = a + (b - a) * t
        return r / np.linalg.norm(r)
    th = np.arccos(d)
    return (np.sin((1 - t) * th) * a + np.sin(t * th) * b) / np.sin(th)


def muestrear(tiempos, valores, t, es_rot):
    if t <= tiempos[0]:
        return valores[0]
    if t >= tiempos[-1]:
        return valores[-1]
    k = np.searchsorted(tiempos, t) - 1
    f = (t - tiempos[k]) / (tiempos[k + 1] - tiempos[k])
    if es_rot:
        return slerp(valores[k], valores[k + 1], f)
    return valores[k] + (valores[k + 1] - valores[k]) * f


# --- texturas PSP --------------------------------------------------------
def a_5650(img):
    a = np.asarray(img.convert('RGB'), dtype=np.uint16)
    r, g, b = a[..., 0] >> 3, a[..., 1] >> 2, a[..., 2] >> 3
    return (r | (g << 5) | (b << 11)).astype('<u2').tobytes()


def a_8888(img):
    return np.asarray(img.convert('RGBA'), dtype=np.uint8).tobytes()


def swizzle(datos, ancho_bytes, alto):
    """Reordena en bloques de 16 bytes × 8 filas (lo que la GE lee más rápido)."""
    filas = np.frombuffer(datos, np.uint8).reshape(alto, ancho_bytes)
    b = filas.reshape(alto // 8, 8, ancho_bytes // 16, 16).transpose(0, 2, 1, 3)
    return b.tobytes()


def textura(ruta, lado, formato):
    """Devuelve cabecera + píxeles listos para la GE (formato 0 = 5650, 3 = 8888)."""
    img = Image.open(ruta)
    img = img.resize((lado, lado), Image.LANCZOS)
    if formato == 0:
        px, bpp = a_5650(img), 2
    else:
        px, bpp = a_8888(img), 4
    px = swizzle(px, lado * bpp, lado)
    return struct.pack('<III', lado, lado, formato) + px


def color_u32(r, g, b, a=1.0):
    c = [max(0, min(255, int(round(v * 255)))) for v in (r, g, b, a)]
    return c[0] | (c[1] << 8) | (c[2] << 16) | (c[3] << 24)
