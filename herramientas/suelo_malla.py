"""La malla de un suelo a partir de una cuadrícula de alturas: pedazos que se recortan con la cámara, su textura y el grano."""
import math
import os

import numpy as np
from PIL import Image

from gltf_escribir import escribir

RES = 513                          # puntos por lado de la cuadrícula de alturas
METROS = 1000.0
PASO = METROS / (RES - 1)          # metros entre puntos
ORILLA = 10.0                      # suelo que se ve más allá del límite de la escena
PEDAZO = 8                         # celdas por lado de cada trozo que se recorta con la cámara
CUADRO = 32                        # celdas por textura: 62,5 m = 512 px
VUELTAS = 5                        # del grano por pedazo: cada 3,1 m


class Malla:
    def __init__(self, ter, terreno_img, nombre, centro, ancho, largo, y0):
        self.ter, self.img, self.nombre, self.c, self.y0 = ter, terreno_img, nombre, centro, y0
        # la parte de la cuadrícula que cubre el suelo y su orilla (a = columna x, b = fila z hacia el sur)
        self.a0 = math.floor((centro[0] - ancho / 2 - ORILLA) / PASO)
        self.b0 = math.ceil((centro[1] + largo / 2 + ORILLA) / PASO)
        self.na = math.ceil((ancho + 2 * ORILLA) / PASO / PEDAZO) * PEDAZO
        self.nb = math.ceil((largo + 2 * ORILLA) / PASO / PEDAZO) * PEDAZO
        A, B = np.meshgrid(np.arange(self.na + 1), np.arange(self.nb + 1), indexing='ij')
        self.fz, self.cx = np.clip(self.b0 - B, 1, 511), np.clip(self.a0 + A, 1, 511)
        h = ter.h
        self.h = h[self.fz, self.cx]
        gx = (h[self.fz, self.cx + 1] - h[self.fz, self.cx - 1]) / (2 * PASO)
        gz = (h[self.fz + 1, self.cx] - h[self.fz - 1, self.cx]) / (2 * PASO)
        n = np.stack([-gx, np.ones_like(gx), gz], -1)
        self.n = n / np.linalg.norm(n, axis=-1, keepdims=True)
        self.x, self.z = (self.a0 + A) * PASO - centro[0], centro[1] - (self.b0 - B) * PASO

    def trozo(self, a, b, na, nb, uv, y=None, color=None, celdas=None):
        """Vértices e índices de un rectángulo de celdas. uv(i, j) con i, j = arreglos dentro del trozo."""
        s = np.s_[a:a + na + 1, b:b + nb + 1]
        i, j = np.meshgrid(np.arange(na + 1), np.arange(nb + 1), indexing='ij')
        alto = self.h[s] - self.y0 if y is None else np.full(i.shape, y - self.y0)
        nor = self.n[s] if y is None else np.broadcast_to([0.0, 1.0, 0.0], (*i.shape, 3))
        partes = [self.x[s][..., None], alto[..., None], self.z[s][..., None], nor, np.stack(uv(i, j), -1)]
        if color is not None:
            partes.append(color[s])
        v = np.concatenate(partes, -1).reshape(-1, 12 if color is not None else 8)
        k = (np.arange(na)[:, None] * (nb + 1) + np.arange(nb)[None]).astype(int)
        if celdas is not None:
            k = k[celdas[a:a + na, b:b + nb]]
        k = k.reshape(-1)
        t = np.stack([k, k + 1, k + nb + 2, k, k + nb + 2, k + nb + 1], 1)
        usados, t = np.unique(t, return_inverse=True)
        return v[usados], t.reshape(-1)

    def suelo(self, salida):
        suelo, grano = [], []
        px = self.img.width / METROS
        grano_uv = lambda i, j: (i * VUELTAS / PEDAZO, j * VUELTAS / PEDAZO)
        for ca in range(0, self.na, CUADRO):
            for cb in range(0, self.nb, CUADRO):
                na, nb = min(CUADRO, self.na - ca), min(CUADRO, self.nb - cb)
                w, l = (2 ** math.ceil(math.log2(q * PASO * px - 1)) for q in (na, nb))
                w, l = min(w, 512), min(l, 512)
                izq, arr = (self.a0 + ca) * PASO * px, (METROS - (self.b0 - cb) * PASO) * px
                an, la = na * PASO * px, nb * PASO * px
                bx, bz = an / (w - 1) / 2, la / (l - 1) / 2   # medio píxel de más: no se nota la unión
                archivo = f'texturas/{self.nombre}_{ca // CUADRO}{cb // CUADRO}.png'
                self.img.resize((w, l), Image.BICUBIC, box=(izq - bx, arr - bz, izq + an + bx, arr + la + bz)
                                ).save(os.path.join(salida, archivo))
                for a in range(ca, ca + na, PEDAZO):
                    for b in range(cb, cb + nb, PEDAZO):
                        uv = lambda i, j: ((0.5 + (w - 1) * (a - ca + i) / na) / w, (0.5 + (l - 1) * (b - cb + j) / nb) / l)
                        suelo.append(('suelo', archivo, *self.trozo(a, b, PEDAZO, PEDAZO, uv)))
                        grano.append(('grano', 'texturas/grano.png', *self.trozo(a, b, PEDAZO, PEDAZO, grano_uv)))
        escribir(salida, 'suelo_' + self.nombre, [('suelo', suelo), ('grano', grano)], {'suelo': 'suelo', 'grano': 'grano'})
