#!/usr/bin/env python3
"""The boxes of the people on the cards of the crowd (crowd01.png, 32 x 8 cells of 128 x 256).

A card used to be drawn as the whole cell, a third of it empty: the phone worked those pixels out only
to throw them away. simple.vert cuts every card to the person with the numbers printed here, one a
cell, 8 bits a side: x0 | x1 << 8 | y0 << 16 | y1 << 24. Run it again when crowd01.png changes.

  python3 tools/crowd/card_boxes.py [crowd01.png]
"""
import pathlib
import sys

import numpy as np
from PIL import Image

HERE = pathlib.Path(__file__).resolve().parents[2]
ATLAS = HERE / "project/app/src/main/assets/media/textures/stadium/crowd01.png"


def boxes(path):
    alpha = np.asarray(Image.open(path).convert("RGBA"))[..., 3]
    out = []
    for row in range(8):
        for column in range(32):
            seen = alpha[row * 256:(row + 1) * 256, column * 128:(column + 1) * 128] > 24
            if not seen.any():
                out.append(0)
                continue
            xs, ys = np.where(seen.sum(0) > 1)[0], np.where(seen.sum(1) > 1)[0]  # no stray texels
            x0, x1 = max(0, (xs[0] - 5) / 128), min(1, (xs[-1] + 6) / 128)
            y0, y1 = max(0, (ys[0] - 8) / 256), min(1, (ys[-1] + 8) / 256)
            sides = int(np.floor(x0 * 255)), int(np.ceil(x1 * 255)), int(np.floor(y0 * 255)), int(np.ceil(y1 * 255))
            out.append(sides[0] | sides[1] << 8 | sides[2] << 16 | sides[3] << 24)
    return out


if __name__ == "__main__":
    v = boxes(sys.argv[1] if len(sys.argv) > 1 else ATLAS)
    rows = ["uvec4(" + ",".join("0x%xu" % x for x in v[i:i + 4]) + ")" for i in range(0, 256, 4)]
    print("const uvec4 fanBoxes[64]=uvec4[64](\n    " +
          ",\n    ".join(",".join(rows[i:i + 2]) for i in range(0, 64, 2)) + ");")
