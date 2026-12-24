"""Comprueba que dos tomas de bh.Film son idénticas píxel a píxel.

Uso: uv run --with pillow --with numpy python Tools/comparar_tomas.py <carpeta> <carpeta>

Sale con código 1 si falta algún fotograma o si alguno difiere.
"""

import sys
from pathlib import Path

import numpy as np
from PIL import Image


def load(path: Path) -> np.ndarray:
    return np.asarray(Image.open(path).convert("RGB"), dtype=int)


def main() -> int:
    first, second = (Path(folder) for folder in sys.argv[1:3])
    names = [sorted(path.name for path in folder.glob("*.png")) for folder in (first, second)]
    if not names[0] or names[0] != names[1]:
        print(f"Las tomas no tienen los mismos fotogramas: {len(names[0])} y {len(names[1])}")
        return 1
    different = 0
    for name in names[0]:
        a, b = load(first / name), load(second / name)
        if a.shape != b.shape:
            print(f"{name}: tamaños distintos")
            different += 1
            continue
        delta = np.abs(a - b).max(axis=2)
        if delta.any():
            different += 1
            print(f"{name}: {np.mean(delta > 0):.2%} de los píxeles, diferencia máxima {delta.max()}")
    print(f"{len(names[0])} fotogramas, {different} distintos")
    return int(different > 0)


if __name__ == "__main__":
    sys.exit(main())
