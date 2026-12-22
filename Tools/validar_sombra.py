"""Contrasta la silueta trazada en GPU con los bordes analíticos de la sombra.

Uso: uv run --with pillow --with numpy python Tools/validar_sombra.py <silueta.png> <espín> <distancia> <fov>

La captura debe hacerse en el plano ecuatorial (inclination=90) con silhouette=1. El borde
analítico es el del fotón ecuatorial crítico visto por un observador estático a esa distancia.
Sale con código 1 si algún borde se desvía más de la tolerancia.
"""

import math
import sys

import numpy as np
from PIL import Image

TOLERANCE_PIXELS = 1.0


def critical_impact(spin: float) -> float:
    photon_orbit = 2 * (1 + math.cos(2 / 3 * math.acos(-spin)))
    return 3 * math.sqrt(photon_orbit) - spin


def edge_angle(angular_momentum: float, spin: float, r: float) -> float:
    """Ángulo entre la dirección radial y el fotón de momento L (E = 1) que llega a la cámara."""
    g_tt = -(1 - 2 / r)
    g_tphi = -2 * spin / r
    g_phiphi = r * r + spin * spin + 2 * spin * spin / r
    local_energy = 1 / math.sqrt(-g_tt)
    momentum = (angular_momentum + g_tphi / g_tt) / math.sqrt(g_phiphi - g_tphi**2 / g_tt)
    return math.asin(momentum / local_energy)


def main() -> int:
    path, spin, distance, fov = sys.argv[1], *map(float, sys.argv[2:5])
    image = np.asarray(Image.open(path).convert("L"), dtype=float)
    height, width = image.shape
    row = (image[height // 2 - 1] + image[height // 2]) / 2
    dark = np.flatnonzero(row < 128)
    if dark.size == 0:
        print("No hay sombra en la fila central")
        return 1
    measured = sorted((dark[0] - width / 2, dark[-1] + 1 - width / 2))

    focal = width / 2 / math.tan(math.radians(fov) / 2)
    extents = [
        focal * math.tan(edge_angle(critical_impact(spin), spin, distance)),
        focal * math.tan(edge_angle(critical_impact(-spin), -spin, distance)),
    ]
    # El lado en el que el fotón acompaña al giro (borde más próximo) queda a la izquierda.
    expected = [-extents[0], extents[1]]
    errors = [m - e for m, e in zip(measured, expected)]
    for name, m, e, err in zip(("izquierdo", "derecho"), measured, expected, errors):
        print(f"borde {name}: medido {m:+.1f} px, analítico {e:+.2f} px, error {err:+.2f} px")
    return int(max(map(abs, errors)) > TOLERANCE_PIXELS)


if __name__ == "__main__":
    sys.exit(main())
