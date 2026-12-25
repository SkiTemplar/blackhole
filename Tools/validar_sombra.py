"""Contrasta la silueta trazada en GPU con los bordes analíticos de la sombra.

Uso: uv run --with pillow --with numpy python Tools/validar_sombra.py <silueta.png> <espín> <distancia> <fov> [quieta|orbita|caida]

La captura debe hacerse en el plano ecuatorial (inclination=90) con silhouette=1; con la cámara en
órbita (motion=1) o en caída (motion=2), además con travel=0. El borde analítico es el del fotón ecuatorial
crítico visto a esa distancia por un observador con ese movimiento. El resto del contorno se contrasta con la
curva de Bardeen (1973), la de los fotones de las órbitas esféricas, como CameraMotion::ShadowEdge.
Sale con código 1 si algún borde se desvía más de la tolerancia o si hay luz dentro de la sombra o sombra fuera.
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


def shadow_contour(spin: float, r: float, velocity: tuple[float, float], samples: int = 1500) -> np.ndarray:
    """Contorno de la sombra en proyección estereográfica (derecha + i arriba), finita aunque desborde la imagen."""
    lapse, drag, length = local_frame(spin, r)
    cosine = np.cos(np.linspace(0, math.pi, samples))
    if abs(spin) < 1e-6:
        orbit = np.full(samples, 3.0)
        impact, eta = math.sqrt(27) * cosine, 27 * (1 - cosine**2)
    else:
        inner, outer = photon_orbit(spin), photon_orbit(-spin)
        orbit = (inner + outer) / 2 - (outer - inner) / 2 * cosine
        impact = (orbit**2 * (3 - orbit) - spin**2 * (orbit + 1)) / (spin * (orbit - 1))
        eta = orbit**3 * (4 * spin**2 - orbit * (orbit - 3) ** 2) / (spin * (orbit - 1)) ** 2
    delta = r * r - 2 * r + spin * spin
    potential = (r * r + spin * spin - spin * impact) ** 2 - delta * (eta + (impact - spin) ** 2)
    energy = (1 - drag * impact) / lapse
    p_r = np.where(r > orbit, 1, -1) * np.sqrt(np.maximum(potential, 0) / (r * r * delta))
    p_theta = np.sqrt(np.maximum(eta, 0)) / r
    p_phi = impact / length
    v_r, v_phi = velocity
    speed2 = v_r**2 + v_phi**2
    gamma = 1 / math.sqrt(1 - speed2)
    along = p_r * v_r + p_phi * v_phi
    push = ((gamma - 1) * along / speed2 if speed2 > 0 else 0.0) - gamma * energy
    seen_energy = gamma * (energy - along)
    half = (-(p_phi + push * v_phi) + 1j * p_theta) / (seen_energy + p_r + push * v_r)
    return np.concatenate([half, np.conj(half[::-1])])


def contour_distance(points: np.ndarray, contour: np.ndarray) -> np.ndarray:
    """Distancia de cada punto al polígono del contorno, no solo a sus vértices: junto al horizonte quedan muy separados."""
    start = contour[None, :]
    side = np.roll(contour, -1)[None, :] - start
    offset = points[:, None] - start
    along = (offset * np.conj(side)).real / np.maximum(np.abs(side) ** 2, 1e-30)
    return np.abs(offset - np.clip(along, 0, 1) * side).min(axis=1)


def misplaced_pixels(dark: np.ndarray, fov: float, contour: np.ndarray) -> tuple[int, int]:
    """Píxeles con luz dentro de la sombra y con sombra fuera, a más de la tolerancia del contorno analítico."""
    height, width = dark.shape
    focal = width / 2 / math.tan(math.radians(fov) / 2)
    x = (np.arange(width) + 0.5 - width / 2) / focal
    y = (height / 2 - np.arange(height) - 0.5) / focal
    norm = np.sqrt(1 + x[None, :] ** 2 + y[:, None] ** 2)
    image = (x[None, :] + 1j * y[:, None]) / (1 + norm)

    # La sombra se ve en forma de estrella desde el centro de su contorno: basta comparar radios.
    center = (contour.real.min() + contour.real.max()) / 2
    angle = np.angle(contour - center)
    order = np.argsort(angle)
    limit = np.interp(np.angle(image - center), angle[order], np.abs(contour - center)[order], period=2 * math.pi)
    inside = np.abs(image - center) < limit

    # Media diagonal: el contorno puede cruzar el píxel sin pasar por su centro.
    allowed = TOLERANCE_PIXELS + math.sqrt(0.5)
    result = []
    for wrong in (inside & ~dark, ~inside & dark):
        rows, columns = np.nonzero(wrong)
        count = 0
        for start in range(0, rows.size, 1000):
            part = slice(start, start + 1000)
            points = image[rows[part], columns[part]]
            pixel = 1 / (focal * norm[rows[part], columns[part]] * (1 + norm[rows[part], columns[part]]))
            count += int((contour_distance(points, contour) > allowed * pixel).sum())
            if count > 10000:
                break  # Ya no hay duda.
        result.append(count)
    return result[0], result[1]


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
    light, shadow = misplaced_pixels(image < 128, fov, shadow_contour(spin, distance, velocity))
    print(f"contorno completo: {light} píxeles con luz dentro de la sombra y {shadow} con sombra fuera")
    return int(max(errors) > TOLERANCE_PIXELS or light > 0 or shadow > 0)


if __name__ == "__main__":
    sys.exit(main())
