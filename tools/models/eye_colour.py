"""2027.58: brown eyes for the squad models.

The iris of the shared eye texture was a grey template, nearly white: from a few metres the whole
eye read as one white spot. The iris gets a colour (its drawing stays), the white of the eye a
shade less light. Run once on the original: eye_colour.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

EYES, RADIUS = ((297, 717), (722, 302)), 133.
BROWN = np.array([80., 48., 27.])

for name in ('donor_squad_skin_6.jpg', 'donor_squad_skin_7.jpg'):
    path = Path(sys.argv[1]) / name
    a = np.asarray(Image.open(path).convert('RGB')).astype(float)
    y, x = np.mgrid[:a.shape[0], :a.shape[1]]
    iris = sum(np.clip((RADIUS - np.hypot(x - cx, y - cy)) / 8 + .5, 0, 1) for cx, cy in EYES)[..., None]
    grey = a.mean(2, keepdims=True) / 255
    if (a * iris).sum((0, 1))[0] > 1.3 * (a * iris).sum((0, 1))[2]:
        print(name, 'is coloured already')
        continue
    a = a * .86 * (1 - iris) + BROWN * (.25 + 1.0 * grey) * np.clip(grey * 6, 0, 1) * iris
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(path, quality=93, subsampling=0)
    print(name, 'done')
