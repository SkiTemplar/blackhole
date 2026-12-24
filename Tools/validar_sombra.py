"""Contrasta la silueta trazada en GPU con los bordes analíticos de la sombra.

Uso: uv run --with pillow --with numpy python Tools/validar_sombra.py <silueta.png> <espín> <distancia> <fov> [quieta|orbita|caida]

La captura debe hacerse en el plano ecuatorial (inclination=90) con silhouette=1; con la cámara en
órbita (motion=1) o en caída (motion=2), además con travel=0. El borde analítico es el del fotón ecuatorial
crítico visto a esa distancia por un observador con ese movimiento.
Sale con código 1 si algún borde se desvía más de la tolerancia o si hay luz dentro de la sombra.
"""

import math
import sys

import numpy as np
from PIL import Image

TOLERANCE_PIXELS = 1.0
MOTIONS = ("quieta", "orbita", "caida")


def photon_orbit(spin: float) -> float:
    return 2 * (1 + math.cos(2 / 3 * math.acos(-spin)))


def critical_impact(spin: float) -> float:
    return 3 * math.sqrt(photon_orbit(spin)) - spin


def local_frame(spin: float, r: float) -> tuple[float, float, float]:
    """Ritmo del reloj, velocidad angular y sqrt(g_phiphi) del observador ecuatorial de momento angular nulo."""
    delta = r * r - 2 * r + spin * spin
    big = (r * r + spin * spin) ** 2 - spin * spin * delta
    return math.sqrt(delta * r * r / big), 2 * spin * r / big, math.sqrt(big) / r


def camera_velocity(motion: str, spin: float, r: float) -> tuple[float, float]:
    """Velocidad (r, phi) de la cámara respecto a ese observador."""
    lapse, drag, length = local_frame(spin, r)
    if motion == "caida":
        return -math.sqrt(1 - lapse * lapse), 0.0
    omega = 1 / (r**1.5 + spin) if motion == "orbita" else 0.0
    return 0.0, length * (omega - drag) / lapse


def edge_tangent(orbit: float, impact: float, spin: float, r: float, velocity: tuple[float, float]) -> float:
    """Posición en la imagen (derecha entre delante; infinita si queda detrás) del fotón crítico, con E = 1, que sale de su órbita circular."""
    lapse, drag, length = local_frame(spin, r)
    energy = (1 - drag * impact) / lapse
    p_phi = impact / length
    # Por dentro de la órbita del fotón, este llega cayendo.
    p_r = math.copysign(math.sqrt(max(energy**2 - p_phi**2, 0.0)), r - orbit)
    v_r, v_phi = velocity
    speed2 = v_r**2 + v_phi**2
    gamma = 1 / math.sqrt(1 - speed2)
    along = p_r * v_r + p_phi * v_phi
    push = ((gamma - 1) * along / speed2 if speed2 > 0 else 0.0) - gamma * energy
    forward, right = p_r + push * v_r, -(p_phi + push * v_phi)
    if forward <= 0:
        return math.copysign(math.inf, right)
    return right / forward


def rows_with_gaps(image: np.ndarray) -> int:
    """Filas en las que la sombra no es un único tramo: hay luz dentro."""
    dark = np.pad(image < 128, ((0, 0), (1, 1)))
    starts = (dark[:, 1:] & ~dark[:, :-1]).sum(axis=1)
    return int((starts > 1).sum())


def main() -> int:
    path, spin, distance, fov = sys.argv[1], *map(float, sys.argv[2:5])
    motion = sys.argv[5] if len(sys.argv) > 5 else "quieta"
    if motion not in MOTIONS:
        print(f"Movimiento desconocido: {motion}; vale uno de {', '.join(MOTIONS)}")
        return 1
    image = np.asarray(Image.open(path).convert("L"), dtype=float)
    height, width = image.shape
    row = (image[height // 2 - 1] + image[height // 2]) / 2
    dark = np.flatnonzero(row < 128)
    if dark.size == 0:
        print("No hay sombra en la fila central")
        return 1
    measured = sorted((dark[0] - width / 2, dark[-1] + 1 - width / 2))

    focal = width / 2 / math.tan(math.radians(fov) / 2)
    velocity = camera_velocity(motion, spin, distance)
    # El fotón que acompaña al giro se ve a la izquierda; la cámara en órbita se mueve hacia la derecha.
    expected = [
        focal * edge_tangent(photon_orbit(spin), critical_impact(spin), spin, distance, velocity),
        focal * edge_tangent(photon_orbit(-spin), -critical_impact(-spin), spin, distance, velocity),
    ]
    errors = []
    for name, m, e in zip(("izquierdo", "derecho"), measured, expected):
        if abs(e) >= width / 2:
            # La sombra desborda la imagen: solo se puede exigir que llegue hasta su orilla.
            errors.append(abs(m - math.copysign(width / 2, e)))
            print(f"borde {name}: fuera de la imagen, la sombra llega a {m:+.1f} px")
            continue
        errors.append(abs(m - e))
        print(f"borde {name}: medido {m:+.1f} px, analítico {e:+.2f} px, error {m - e:+.2f} px")
    if min(map(abs, expected)) >= width / 2:
        print("Ningún borde cae dentro de la imagen: no se ha comprobado nada")
        return 1
    gaps = rows_with_gaps(image)
    if gaps:
        print(f"Hay luz dentro de la sombra en {gaps} filas")
    return int(max(errors) > TOLERANCE_PIXELS or gaps > 0)


if __name__ == "__main__":
    sys.exit(main())
