"""Prepara un suelo para el editor de terrenos: sus texturas sin pintar y las pinturas disponibles.

Uso: python3 -I terreno_abrir.py <suelo.gltf> <salida.raw>
Salida: n (int) y por pintura: nombre (16 bytes), ancho, alto, RGBA; luego n texturas del suelo en el orden
del .mpsp: ancho, alto (int), x0 x1 z0 z1 (float), RGBA; y las formas
del pincel (assets/pinceles), igual que las pinturas.
"""
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from esculpido import Esculpido, carpeta_pinturas  # noqa: E402
from gltf_lib import Gltf  # noqa: E402
from texturas_imp import cargar_imagen, potencia2  # noqa: E402

ruta, salida = sys.argv[1:3]
gl = Gltf(ruta)
d = carpeta_pinturas(ruta)
nombres = sorted(f[:-4] for f in os.listdir(d) if f.endswith('.png') and len(f) <= 19) if d else []
out = bytearray(struct.pack('<i', len(nombres)))
for n in nombres:
    im = Image.open(os.path.join(d, n + '.png')).convert('RGBA')
    out += n.encode().ljust(16, b'\0') + struct.pack('<2i', *im.size) + im.tobytes()
vistas = []
for malla in gl.g['meshes']:
    for p in malla['primitives']:
        m = gl.g['materials'][p['material']]
        ti = m['pbrMetallicRoughness']['baseColorTexture']['index']
        if m['name'] == 'suelo' and ti not in vistas:
            vistas.append(ti)
out += struct.pack('<i', len(vistas))
for ti in vistas:
    im = cargar_imagen(gl, ruta, ruta, ti).convert('RGBA')
    t = max(16, potencia2(im.width, 512)), max(8, potencia2(im.height, 512))
    if im.size != t:
        im = im.resize(t, Image.LANCZOS)
    out += struct.pack('<2i4f', *im.size, *Esculpido.cuadro(gl, ti)) + np.asarray(im).tobytes()
# las formas del pincel del usuario (assets/pinceles: blanco pinta), de 64 px a lo más
d = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(ruta))), 'pinceles')
nombres = sorted(f[:-4] for f in os.listdir(d) if f.endswith('.png') and len(f) <= 19) if os.path.isdir(d) else []
out += struct.pack('<i', len(nombres))
for n in nombres:
    im = Image.open(os.path.join(d, n + '.png')).convert('RGBA')
    im.thumbnail((64, 64), Image.LANCZOS)
    out += n.encode().ljust(16, b'\0')[:16] + struct.pack('<2i', *im.size) + im.tobytes()
open(salida, 'wb').write(out)
