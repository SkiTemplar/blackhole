"""Genera Content/Sky a partir de los datos públicos del cielo real.

Uso: uv run --with openexr --with numpy --with pillow python Tools/generar_cielo.py <mapa.exr> <hipparcos.tsv>

  mapa.exr       milkyway_2020_8k_gal.exr, NASA SVS 4851 (https://svs.gsfc.nasa.gov/4851/): Vía Láctea en
                 coordenadas galácticas, sin las estrellas de Hipparcos y Tycho.
  hipparcos.tsv  Catálogo I/239/hip_main de VizieR (asu-tsv) con HIP, Vmag, RAICRS, DEICRS y B-V.

Escribe ViaLactea.jpg (sRGB; 1,0 equivale a MAP_WHITE del original) y Estrellas.bin (cinco float32
por estrella: dirección galáctica unitaria, magnitud visual y temperatura).
"""

import sys
from pathlib import Path

import numpy as np
import OpenEXR
from PIL import Image

MAP_WHITE = 0.35
JPEG_QUALITY = 90
DEFAULT_COLOR_INDEX = 0.6  # Para las estrellas sin B-V medido.
OUTPUT = Path(__file__).resolve().parent.parent / "Content" / "Sky"

# Rotación de ICRS a coordenadas galácticas (documentación de Hipparcos, ESA 1997).
ICRS_TO_GALACTIC = np.array([
    [-0.0548755604, -0.8734370902, -0.4838350155],
    [+0.4941094279, -0.4448296300, +0.7469822445],
    [-0.8676661490, -0.1980763734, +0.4559837762],
])


def encode_srgb(linear: np.ndarray) -> np.ndarray:
    return np.where(linear <= 0.0031308, 12.92 * linear, 1.055 * np.power(linear, 1 / 2.4) - 0.055)


def color_temperature(color_index: np.ndarray) -> np.ndarray:
    """Temperatura efectiva a partir de B-V: Ballesteros (2012)."""
    scaled = 0.92 * np.clip(color_index, -0.4, 2.5)
    return 4600 * (1 / (scaled + 1.7) + 1 / (scaled + 0.62))


def write_map(source: str) -> None:
    pixels = OpenEXR.File(source).channels()["RGB"].pixels.astype(np.float32)
    encoded = encode_srgb(np.clip(pixels / MAP_WHITE, 0, 1))
    image = Image.fromarray((encoded * 255 + 0.5).astype(np.uint8))
    image.save(OUTPUT / "ViaLactea.jpg", quality=JPEG_QUALITY, subsampling=0)


def read_stars(source: str) -> np.ndarray:
    rows = []
    for line in Path(source).read_text(encoding="utf-8").splitlines():
        fields = [field.strip() for field in line.split("\t")]
        if len(fields) == 5 and fields[0].isdigit() and all(fields[1:4]):
            rows.append([float(value) if value else DEFAULT_COLOR_INDEX for value in fields[1:]])
    return np.array(rows)


def write_stars(source: str) -> int:
    magnitude, ra, dec, color_index = read_stars(source).T
    ra, dec = np.radians(ra), np.radians(dec)
    icrs = np.stack([np.cos(dec) * np.cos(ra), np.cos(dec) * np.sin(ra), np.sin(dec)])
    table = np.column_stack([(ICRS_TO_GALACTIC @ icrs).T, magnitude, color_temperature(color_index)])
    table[np.argsort(magnitude)].astype("<f4").tofile(OUTPUT / "Estrellas.bin")
    return len(table)


def main() -> None:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    write_map(sys.argv[1])
    print(f"{write_stars(sys.argv[2])} estrellas")


if __name__ == "__main__":
    main()
