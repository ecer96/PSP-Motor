"""Hace un suelo plano de pasto para una escena, listo para el editor de terrenos.
Usa <proyecto>/assets/pinturas/pasto.png y assets/suelos/texturas/grano.png.

Uso: python3 -I terreno_nuevo.py <carpeta del proyecto> <escena> <ancho> <largo>
"""
import os
import sys
import types

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from suelo_malla import RES, Malla  # noqa: E402

proyecto, escena, ancho, largo = sys.argv[1], sys.argv[2], float(sys.argv[3]), float(sys.argv[4])
salida = os.path.join(proyecto, 'assets/suelos')
if os.path.exists(os.path.join(salida, f'suelo_{escena}.gltf')):
    raise SystemExit(f'suelo_{escena} ya existe')
if max(ancho, largo) > 400:
    raise SystemExit('muy grande para la PSP (400 m de lado como mucho)')
pasto = np.asarray(Image.open(os.path.join(proyecto, 'assets/pinturas/pasto.png')).convert('RGB'))
os.makedirs(os.path.join(salida, 'texturas'), exist_ok=True)
rep = [8192 // pasto.shape[0] + 1, 8192 // pasto.shape[1] + 1, 1]
img = Image.fromarray(np.tile(pasto, rep)[:8192, :8192])
Image.MAX_IMAGE_PIXELS = None
Malla(types.SimpleNamespace(h=np.zeros((RES, RES))), img, escena, (500.0, 500.0), ancho, largo, 0.0).suelo(salida)
print(f'suelo_{escena} listo')
