"""Por dónde estorba un modelo visto desde arriba: la misma cuenta que nucleo/huella.c."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gltf_lib import Gltf  # noqa: E402

PASO, DE, A, CORTES = 0.25, 0.6, 1.6, 5


def rayas(ruta, escala):
    """Puntos (x, z) del modelo, a su escala, por donde pasan sus paredes a la altura del cuerpo."""
    from importar import mundos
    g = Gltf(ruta)
    w, sale = mundos(g), []
    for i, n in enumerate(g.g['nodes']):
        for p in g.g['meshes'][n['mesh']]['primitives'] if 'mesh' in n else ():
            v = g.acc(p['attributes']['POSITION'])
            idx = g.acc(p['indices']).astype(int) if 'indices' in p else np.arange(len(v))
            t = ((np.c_[v, np.ones(len(v))] @ w[i].T)[:, :3] * escala)[idx].reshape(-1, 3, 3)
            for y in np.linspace(DE, A, CORTES):
                for tri in t[(t[:, :, 1].min(1) < y) & (t[:, :, 1].max(1) >= y)]:
                    q = [u + (b - u) * (y - u[1]) / (b[1] - u[1]) for u, b in zip(tri, np.roll(tri, -1, 0)) if (u[1] < y) != (b[1] < y)]
                    if len(q) >= 2:
                        k = np.linspace(0, 1, int(math.dist(q[0], q[1]) / (PASO / 2)) + 2)[:, None]
                        sale.append((q[0] + (q[1] - q[0]) * k)[:, [0, 2]])
    return np.concatenate(sale) if sale else np.zeros((0, 2))
