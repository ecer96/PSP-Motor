"""Texturas del importador: buscar la imagen, reducirla y pasarla a 8 bits con paleta."""
import os
import struct

import numpy as np
from PIL import Image


def potencia2(n, tope):
    p = 8
    while p * 2 <= min(n, tope):
        p *= 2
    return p


def cargar_imagen(gl, ruta_gltf, entrada, idx_tex):
    img = gl.g['images'][gl.g['textures'][idx_tex]['source']]
    uri = img.get('uri', '')
    bases = [os.path.dirname(ruta_gltf), os.path.dirname(entrada),
             os.path.join(os.path.dirname(entrada), 'Texturas'),
             os.path.join(os.path.dirname(entrada), 'textures')]
    for b in bases:
        for nombre in (uri, os.path.basename(uri.replace('\\', '/'))):
            r = os.path.join(b, nombre)
            if nombre and os.path.isfile(r):
                return Image.open(r)
    print('  aviso: no encontré la textura', uri)
    return None


def textura_bytes(img, lado_max):
    w, h = potencia2(img.width, lado_max), potencia2(img.height, lado_max)
    im = img.convert('RGBA').resize((w, h), Image.LANCZOS)
    a = np.asarray(im)
    alfa = bool((a[..., 3] < 250).any())
    fmt = 3 if alfa else 0                        # 8888 si tiene transparencia; si no, 5650
    return struct.pack('<III', w, h, fmt) + a.tobytes(), alfa


def cuantizar(im):
    """(paleta RGBA de 256, índices): los 256 colores que mejor representan la imagen."""
    a = np.asarray(im)
    unicos, cual = np.unique(a.reshape(-1, 4), axis=0, return_inverse=True)
    if len(unicos) <= 256:                        # caben todos: exactos, sin juntar los casi transparentes
        pal = np.zeros((256, 4), np.uint8)
        pal[:len(unicos)] = unicos
        return pal.tobytes(), cual.reshape(-1).astype(np.uint8).tobytes()
    if (a[..., 3] < 250).any():
        q = im.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    else:
        q = im.convert('RGB').quantize(256, method=Image.Quantize.MEDIANCUT, kmeans=2,
                                       dither=Image.Dither.NONE)
    ind = np.asarray(q, np.uint8)
    pal = np.zeros((256, 4), np.uint8)
    pal[:, 3] = 255
    px, ii = a.reshape(-1, 4).astype(np.float64), ind.reshape(-1)
    n = np.bincount(ii, minlength=256)
    for c in range(4):                            # color de cada entrada = promedio de sus píxeles
        s = np.bincount(ii, px[:, c], 256)
        pal[:, c] = np.where(n > 0, np.round(s / np.maximum(n, 1)), pal[:, c])
    return pal.tobytes(), ind.tobytes()


def recorte(uvs, w, h):
    """Rectángulo (x, y, ancho, alto) en potencias de 2 que cubre los UV usados, o None si es todo."""
    uv = np.concatenate(uvs)
    if uv.min() < 0 or uv.max() > 1:
        return None                               # textura repetida: se queda entera
    caja = []
    for eje, lado in ((0, w), (1, h)):
        a = max(0, int(np.floor(uv[:, eje].min() * lado)) - 2)
        b = min(lado, int(np.ceil(uv[:, eje].max() * lado)) + 2)
        t = 16
        while t < b - a:
            t *= 2
        t = min(t, lado)
        caja.append((min(a, lado - t), t))
    (x, cw), (y, ch) = caja
    return None if (cw, ch) == (w, h) else (x, y, cw, ch)


def textura_paleta(img, lado_max, uvs):
    """Textura formato 5 (T8 + paleta) y el recorte aplicado (u0, v0, escala_u, escala_v)."""
    w, h = max(16, potencia2(img.width, lado_max)), max(8, potencia2(img.height, lado_max))
    im = img.convert('RGBA')
    if im.size != (w, h):
        im = im.resize((w, h), Image.LANCZOS)
    r, ajuste = recorte(uvs, w, h), (0.0, 0.0, 1.0, 1.0)
    if r and r[2] * r[3] * 4 > w * h:
        r = None                                  # entera: el motor la comparte con el modelo hermano
    if r:
        x, y, cw, ch = r
        im = im.crop((x, y, x + cw, y + ch))
        ajuste = (x / w, y / h, w / cw, h / ch)
        w, h = cw, ch
    alfa = bool((np.asarray(im)[..., 3] < 250).any())
    pal, ind = cuantizar(im)
    return struct.pack('<III', w, h, 5) + pal + ind, alfa, ajuste
