"""Archivos .esculpido del editor de terrenos: lo que se subió, bajó y pintó encima de un suelo.

Van junto al modelo (suelo_<escena>.gltf → suelo_<escena>.esculpido) y el importador los aplica, así el
terreno original se puede volver a traer sin perderlos. Formato (little endian):
  'TER1' | nx nz (int) x0 z0 paso (float) | px pz (int) qx0 qz0 qpaso (float) | n (int) | n nombres de 16 bytes
  | metros de más por punto: nx × nz float | cuánto cubre cada pintura: n × px × pz bytes
Los puntos van por columnas (x) y dentro de cada una por z. Las pinturas son assets/pinturas/<nombre>.png.
"""
import os
import struct

import numpy as np
from PIL import Image

PIXELES_POR_METRO = 8.192


def carpeta_pinturas(ruta):
    """assets/pinturas, subiendo desde un archivo de assets."""
    d = os.path.dirname(os.path.abspath(ruta))
    while os.path.dirname(d) != d:
        if os.path.isdir(os.path.join(d, 'pinturas')):
            return os.path.join(d, 'pinturas')
        d = os.path.dirname(d)
    return None


def bilineal(m, i, j):
    """m[i, j] entre puntos; afuera se repite la orilla."""
    i, j = np.clip(i, 0, m.shape[0] - 1.0001), np.clip(j, 0, m.shape[1] - 1.0001)
    a, b = i.astype(int), j.astype(int)
    u, v = i - a, j - b
    return m[a, b] * (1 - u) * (1 - v) + m[a + 1, b] * u * (1 - v) + m[a, b + 1] * (1 - u) * v + m[a + 1, b + 1] * u * v


class Esculpido:
    def __init__(self, ruta):
        b = open(ruta, 'rb').read()
        if b[:4] != b'TER1':
            raise SystemExit(f'{os.path.basename(ruta)}: no es un .esculpido')
        nx, nz, self.x0, self.z0, self.paso, px, pz, self.qx, self.qz, self.qpaso, n = struct.unpack_from('<2i3f2i3fi', b, 4)
        k = 4 + 44
        self.nombres = [b[k + 16 * i:k + 16 * i + 16].split(b'\0')[0].decode() for i in range(n)]
        k += 16 * n
        self.d = np.frombuffer(b, '<f4', nx * nz, k).reshape(nx, nz).astype(np.float64)
        self.p = np.frombuffer(b, np.uint8, n * px * pz, k + 4 * nx * nz).reshape(n, px, pz)
        gx, gz = np.zeros_like(self.d), np.zeros_like(self.d)
        gx[1:-1], gz[:, 1:-1] = (self.d[2:] - self.d[:-2]), (self.d[:, 2:] - self.d[:, :-2])
        self.gx, self.gz = gx / (2 * self.paso), gz / (2 * self.paso)
        self.pinturas = carpeta_pinturas(ruta)

    @classmethod
    def de_modelo(cls, ruta):
        r = os.path.splitext(ruta)[0] + '.esculpido'
        return cls(r) if os.path.isfile(r) else None

    def _en(self, m, x, z):
        return bilineal(m, (np.asarray(x, float) - self.x0) / self.paso, (np.asarray(z, float) - self.z0) / self.paso)

    def altura(self, x, z):
        return self._en(self.d, x, z)

    def mover(self, pos, nor):
        """Vértices y normales con la altura de más (la normal se inclina lo que cambió la pendiente)."""
        x, z = pos[:, 0], pos[:, 2]
        p = pos.copy()
        p[:, 1] += self.altura(x, z)
        ny = np.maximum(nor[:, 1], 1e-3)
        n = np.stack([nor[:, 0] / ny - self._en(self.gx, x, z), np.ones(len(p)), nor[:, 2] / ny - self._en(self.gz, x, z)], 1)
        return p.astype(np.float32), (n / np.linalg.norm(n, axis=1, keepdims=True)).astype(np.float32)

    @staticmethod
    def cuadro(gl, ti):
        """Metros que cubre una textura del suelo (x en u=0 y u=1, z en v=0 y v=1)."""
        pos, uv = [], []
        for malla in gl.g['meshes']:
            for p in malla['primitives']:
                m = gl.g['materials'][p['material']]
                if m.get('pbrMetallicRoughness', {}).get('baseColorTexture', {}).get('index') == ti:
                    pos.append(gl.acc(p['attributes']['POSITION']).astype(float))
                    uv.append(gl.acc(p['attributes']['TEXCOORD_0']).astype(float))
        pos, uv, sale = np.concatenate(pos), np.concatenate(uv), []
        for eje, c in ((0, 0), (2, 1)):
            a, b = uv[:, c].argmin(), uv[:, c].argmax()
            k = (pos[b, eje] - pos[a, eje]) / (uv[b, c] - uv[a, c])
            sale += [pos[a, eje] - uv[a, c] * k, pos[a, eje] + (1 - uv[a, c]) * k]
        return sale

    def pintar(self, img, x0, x1, z0, z1):
        """La imagen del suelo con las pinturas encima (igual que Terreno::componer del editor)."""
        a = np.asarray(img.convert('RGB')).astype(np.float64)
        h, w = a.shape[:2]
        x = x0 + (np.arange(w) + 0.5) / w * (x1 - x0)
        z = z0 + (np.arange(h) + 0.5) / h * (z1 - z0)
        X, Z = np.meshgrid(x, z)
        sale, resto, total = np.zeros_like(a), np.ones((h, w)), np.zeros((h, w))
        for nombre, capa in zip(self.nombres, self.p):
            r = os.path.join(self.pinturas or '', nombre + '.png')
            if not capa.any():
                continue
            if not os.path.isfile(r):
                print(f'  aviso: falta la pintura {nombre}.png')
                continue
            t = np.asarray(Image.open(r).convert('RGB')).astype(np.float64)
            m = bilineal(capa.astype(np.float64), (X - self.qx) / self.qpaso, (Z - self.qz) / self.qpaso) / 255
            i, j = np.floor(Z * PIXELES_POR_METRO).astype(int) % t.shape[0], np.floor(X * PIXELES_POR_METRO).astype(int) % t.shape[1]
            f = m ** 4                             # a la cuarta: gana una y la orilla sale nítida
            sale += t[i, j] * f[..., None]
            total += f
            resto -= m
        resto = np.clip(resto, 0, 1) ** 4
        a = (a * resto[..., None] + sale) / (total + resto)[..., None]
        return Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8))
